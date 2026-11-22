/* Experiment variant of mod_positions: the whole tree and the postal-code links
 * are read into memory once, in post_config (in the Apache parent, before the
 * children fork, so the pages are shared copy-on-write). Requests never touch
 * the filesystem. A graceful restart reloads the data.
 *
 * The response code is the same as ../../../../mod_positions.c (same brigade
 * code for /positions, same json-c calls for /tree and /italiancaps), so only the
 * data source changes. Children keep the readdir order seen at load time, which
 * is the order the disk version sees on an unchanged directory.
 *
 * Known differences from the disk version, none of them present in the
 * benchmark data: symbolic links inside the tree are not followed, and changes
 * on disk are seen only after a graceful restart. */

#include <string.h>
#include <stdlib.h>
#include <httpd.h>
#include <http_log.h>
#include <http_protocol.h>
#include <http_config.h>
#include <http_core.h>
#include <ap_config.h>
#include <ap_mpm.h>
#include "apr_buckets.h"
#include "apr_strings.h"
#include "apr_hash.h"
#include "apr_time.h"
#include "apr_file_info.h"
#include "apr_file_io.h"
#include <unistd.h>
#include <limits.h>
#include <json-c/json.h>

module AP_MODULE_DECLARE_DATA positions_ram_module;

/* ---- in-memory data ---- */
typedef struct pnode {
	const char *name;
	struct pnode **children; /* readdir order, used for output */
	struct pnode **sorted;   /* same nodes sorted by name, used for lookup */
	int nchildren;
	int readable;            /* 0 if apr_dir_open failed at load time */
} pnode;

typedef struct {
	pnode *root;         /* NULL if the data root could not be opened */
	apr_hash_t *caps;    /* 5-digit code -> path with the data root removed */
	apr_size_t nodes;
} dataset;

/* ---- server configuration ---- */
typedef struct {
	const char *data_root;
	const char *postal_root;
	dataset *ds;
} positions_server_cfg;

#define DEFAULT_DATA_ROOT "/tree"
#define DEFAULT_POSTAL_ROOT "/cap"

static void *create_server_cfg(apr_pool_t *pool, server_rec *server) {
	return apr_pcalloc(pool, sizeof(positions_server_cfg));
}

static void *merge_server_cfg(apr_pool_t *pool, void *base_void, void *add_void) {
	positions_server_cfg *base = base_void;
	positions_server_cfg *add = add_void;
	positions_server_cfg *cfg = apr_pcalloc(pool, sizeof(positions_server_cfg));
	cfg->data_root = add->data_root ? add->data_root : base->data_root;
	cfg->postal_root = add->postal_root ? add->postal_root : base->postal_root;
	return cfg;
}

static const char *set_data_root(cmd_parms *cmd, void *dummy, const char *arg) {
	positions_server_cfg *cfg = ap_get_module_config(cmd->server->module_config, &positions_ram_module);
	cfg->data_root = arg;
	return NULL;
}

static const char *set_postal_root(cmd_parms *cmd, void *dummy, const char *arg) {
	positions_server_cfg *cfg = ap_get_module_config(cmd->server->module_config, &positions_ram_module);
	cfg->postal_root = arg;
	return NULL;
}

static const command_rec positions_cmds[] = {
	AP_INIT_TAKE1("PositionsDataRoot", set_data_root, NULL, RSRC_CONF,
		"Filesystem root of the geographical tree (default /tree)"),
	AP_INIT_TAKE1("PositionsPostalRoot", set_postal_root, NULL, RSRC_CONF,
		"Filesystem root of the postal-code symlinks (default /cap)"),
	{NULL}
};

static dataset *dataset_of(const request_rec *request) {
	positions_server_cfg *cfg = ap_get_module_config(request->server->module_config, &positions_ram_module);
	return cfg->ds;
}

/* ---- loading ---- */
static int cmp_node(const void *a, const void *b) {
	return strcmp((*(pnode *const *)a)->name, (*(pnode *const *)b)->name);
}

/* Fills node with the subdirectories of path, recursively. Temporary memory
 * (directory handles, paths) lives in a subpool destroyed before returning, so
 * the parent process does not keep a large freed pool after loading. */
static void load_dir(apr_pool_t *pool, apr_pool_t *tmp_parent, pnode *node, const char *path, apr_size_t *count) {
	apr_pool_t *tmp;
	apr_dir_t *dir;
	apr_finfo_t dirent;

	apr_pool_create(&tmp, tmp_parent);
	if (apr_dir_open(&dir, path, tmp) != APR_SUCCESS) {
		node->readable = 0;
		apr_pool_destroy(tmp);
		return;
	}
	node->readable = 1;
	apr_array_header_t *kids = apr_array_make(tmp, 16, sizeof(pnode *));
	while (apr_dir_read(&dirent, APR_FINFO_NAME | APR_FINFO_TYPE, dir) == APR_SUCCESS) {
		if (dirent.filetype != APR_DIR || strcmp(dirent.name, ".") == 0 || strcmp(dirent.name, "..") == 0) {
			continue;
		}
		pnode *child = apr_pcalloc(pool, sizeof(pnode));
		child->name = apr_pstrdup(pool, dirent.name);
		APR_ARRAY_PUSH(kids, pnode *) = child;
	}
	apr_dir_close(dir);

	node->nchildren = kids->nelts;
	if (kids->nelts > 0) {
		apr_size_t bytes = sizeof(pnode *) * kids->nelts;
		node->children = apr_pmemdup(pool, kids->elts, bytes);
		node->sorted = apr_pmemdup(pool, kids->elts, bytes);
		qsort(node->sorted, kids->nelts, sizeof(pnode *), cmp_node);
	}
	*count += kids->nelts;
	for (int i = 0; i < node->nchildren; i++) {
		pnode *child = node->children[i];
		load_dir(pool, tmp, child, apr_pstrcat(tmp, path, "/", child->name, NULL), count);
	}
	apr_pool_destroy(tmp);
}

/* Reads every 5-digit link in postal_root and keeps the same result the disk
 * version computes per request: the target with the data root removed, or
 * nothing (404) if the target is not under the data root. */
static void load_caps(apr_pool_t *pool, apr_pool_t *ptemp, dataset *ds, const char *data_root, const char *postal_root) {
	apr_pool_t *tmp;
	apr_dir_t *dir;
	apr_finfo_t dirent;
	const size_t tree_len = strlen(data_root);

	ds->caps = apr_hash_make(pool);
	apr_pool_create(&tmp, ptemp);
	if (apr_dir_open(&dir, postal_root, tmp) != APR_SUCCESS) {
		apr_pool_destroy(tmp);
		return;
	}
	while (apr_dir_read(&dirent, APR_FINFO_NAME, dir) == APR_SUCCESS) {
		const char *code = dirent.name;
		if (strlen(code) != 5 || strspn(code, "0123456789") != 5) {
			continue;
		}
		char target_path[PATH_MAX];
		const char *link = apr_psprintf(tmp, "%s//%s", postal_root, code);
		ssize_t len = readlink(link, target_path, sizeof(target_path) - 1);
		if (len <= 0) {
			continue;
		}
		target_path[len] = '\0';
		if ((size_t)len > tree_len && strncmp(target_path, data_root, tree_len) == 0) {
			apr_hash_set(ds->caps, apr_pstrdup(pool, code), 5, apr_pstrdup(pool, target_path + tree_len));
		}
	}
	apr_dir_close(dir);
	apr_pool_destroy(tmp);
}

static dataset *load_dataset(apr_pool_t *pconf, apr_pool_t *ptemp, const char *data_root, const char *postal_root, server_rec *s) {
	apr_time_t start = apr_time_now();
	apr_pool_t *pool;
	apr_pool_create(&pool, pconf);
	dataset *ds = apr_pcalloc(pool, sizeof(dataset));

	apr_finfo_t finfo;
	if (apr_stat(&finfo, data_root, APR_FINFO_TYPE, ptemp) == APR_SUCCESS && finfo.filetype == APR_DIR) {
		ds->root = apr_pcalloc(pool, sizeof(pnode));
		ds->root->name = "";
		load_dir(pool, ptemp, ds->root, data_root, &ds->nodes);
	}
	load_caps(pool, ptemp, ds, data_root, postal_root);
	ap_log_error(APLOG_MARK, APLOG_NOTICE, 0, s,
		"positions_ram: loaded %" APR_SIZE_T_FMT " nodes and %u postal codes from %s in %" APR_TIME_T_FMT " ms",
		ds->nodes, apr_hash_count(ds->caps), data_root, apr_time_as_msec(apr_time_now() - start));
	return ds;
}

static int positions_post_config(apr_pool_t *pconf, apr_pool_t *plog, apr_pool_t *ptemp, server_rec *s) {
	/* Apache reads the configuration twice at startup; load only on the real pass. */
	if (ap_state_query(AP_SQ_MAIN_STATE) == AP_SQ_MS_CREATE_PRE_CONFIG) {
		return OK;
	}
	apr_hash_t *loaded = apr_hash_make(ptemp);
	for (server_rec *sv = s; sv; sv = sv->next) {
		positions_server_cfg *cfg = ap_get_module_config(sv->module_config, &positions_ram_module);
		const char *data_root = cfg->data_root ? cfg->data_root : DEFAULT_DATA_ROOT;
		const char *postal_root = cfg->postal_root ? cfg->postal_root : DEFAULT_POSTAL_ROOT;
		const char *key = apr_pstrcat(ptemp, data_root, "\n", postal_root, NULL);
		dataset *ds = apr_hash_get(loaded, key, APR_HASH_KEY_STRING);
		if (!ds) {
			ds = load_dataset(pconf, ptemp, data_root, postal_root, s);
			apr_hash_set(loaded, key, APR_HASH_KEY_STRING, ds);
		}
		cfg->ds = ds;
	}
	return OK;
}

/* ---- lookup ---- */
static const pnode *child_named(const pnode *node, const char *name, size_t len) {
	int lo = 0, hi = node->nchildren - 1;
	while (lo <= hi) {
		int mid = lo + (hi - lo) / 2;
		const char *n = node->sorted[mid]->name;
		int c = strncmp(n, name, len);
		if (c == 0) {
			c = (unsigned char)n[len];
		}
		if (c == 0) {
			return node->sorted[mid];
		}
		if (c < 0) {
			lo = mid + 1;
		}
		else {
			hi = mid - 1;
		}
	}
	return NULL;
}

/* Resolves the part of the URI after the endpoint prefix, as the filesystem
 * would resolve data_root + path: empty components and "." are ignored. A path
 * that does not start with "/" (e.g. /positionsfoo) names a sibling of the data
 * root on disk, which is not part of the dataset. */
static const pnode *find_node(const dataset *ds, const char *path) {
	if (!ds || !ds->root || (*path && *path != '/')) {
		return NULL;
	}
	const pnode *node = ds->root;
	const char *s = path;
	while (*s) {
		while (*s == '/') {
			s++;
		}
		if (!*s) {
			break;
		}
		const char *slash = strchr(s, '/');
		size_t len = slash ? (size_t)(slash - s) : strlen(s);
		if (!(len == 1 && s[0] == '.')) {
			if (!node->readable) {
				return NULL;
			}
			node = child_named(node, s, len);
			if (!node) {
				return NULL;
			}
		}
		s += len;
	}
	return node;
}

/* ---- JSON error responses (same as the disk version) ---- */
static int json_error(request_rec *request, int status) {
	const char *code;
	switch (status) {
		case HTTP_NOT_FOUND:          code = "not_found"; break;
		case HTTP_FORBIDDEN:          code = "forbidden"; break;
		case HTTP_METHOD_NOT_ALLOWED: code = "method_not_allowed"; break;
		default:                      code = "internal_error"; break;
	}
	request->status = status;
	ap_set_content_type(request, "application/json");
	ap_rprintf(request, "{\"error\":\"%s\"}", code);
	return OK;
}

/* ---- positions handler ---- */
static void brigade_put_json_string(apr_bucket_brigade *bb, const char *s) {
	apr_brigade_putc(bb, NULL, NULL, '"');
	const char *run = s;
	for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
		if (*p == '"' || *p == '\\' || *p < 0x20) {
			apr_brigade_write(bb, NULL, NULL, run, (const char *)p - run);
			switch (*p) {
				case '"':  apr_brigade_puts(bb, NULL, NULL, "\\\""); break;
				case '\\': apr_brigade_puts(bb, NULL, NULL, "\\\\"); break;
				case '\b': apr_brigade_puts(bb, NULL, NULL, "\\b"); break;
				case '\f': apr_brigade_puts(bb, NULL, NULL, "\\f"); break;
				case '\n': apr_brigade_puts(bb, NULL, NULL, "\\n"); break;
				case '\r': apr_brigade_puts(bb, NULL, NULL, "\\r"); break;
				case '\t': apr_brigade_puts(bb, NULL, NULL, "\\t"); break;
				default:   apr_brigade_printf(bb, NULL, NULL, "\\u%04x", *p); break;
			}
			run = (const char *)p + 1;
		}
	}
	apr_brigade_puts(bb, NULL, NULL, run);
	apr_brigade_putc(bb, NULL, NULL, '"');
}

static const char *strip_prefix(const request_rec *request, const char *prefix) {
	size_t n = strlen(prefix);
	return strncmp(request->uri, prefix, n) == 0 ? request->uri + n : NULL;
}

static int positions_handler(request_rec *request) {
	if (!request->handler || strcmp(request->handler, "positions")) {
		return DECLINED;
	}
	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "positions is processing a request");

	const char *request_path = strip_prefix(request, "/positions");
	if (!request_path) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	if (strstr(request_path, "..") != NULL) {
		ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}
	request->content_type = "application/json";

	const pnode *node = find_node(dataset_of(request), request_path);
	if (!node || !node->readable) {
		return json_error(request, HTTP_NOT_FOUND);
	}

	apr_pool_t *pool;
	apr_pool_create(&pool, request->pool);
	apr_bucket_brigade *bb = apr_brigade_create(pool, request->connection->bucket_alloc);
	apr_brigade_printf(bb, NULL, NULL, "[");
	for (int i = 0; i < node->nchildren; i++) {
		if (i > 0) {
			apr_brigade_printf(bb, NULL, NULL, ", ");
		}
		brigade_put_json_string(bb, node->children[i]->name);
	}
	apr_brigade_printf(bb, NULL, NULL, "]");

	apr_size_t len = 0;
	for (apr_bucket *b = APR_BRIGADE_FIRST(bb); b != APR_BRIGADE_SENTINEL(bb); b = APR_BUCKET_NEXT(b)) {
		if (!APR_BUCKET_IS_METADATA(b)) {
			const char *data;
			apr_size_t data_len;
			apr_bucket_read(b, &data, &data_len, APR_BLOCK_READ);
			len += data_len;
		}
	}
	apr_table_setn(request->headers_out, "Content-Length", apr_itoa(request->pool, len));
	ap_pass_brigade(request->output_filters, bb);
	apr_pool_destroy(pool);
	return OK;
}

/* ---- tree handler ---- */
static void add_children(json_object *jobj, const pnode *node) {
	for (int i = 0; i < node->nchildren; i++) {
		json_object *sub = json_object_new_object();
		json_object_object_add(jobj, node->children[i]->name, sub);
		add_children(sub, node->children[i]);
	}
}

static int tree_handler(request_rec *request) {
	if (!request->handler || strcmp(request->handler, "tree")) {
		return DECLINED;
	}
	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "tree is processing a request");

	const char *request_tree = strip_prefix(request, "/tree");
	if (!request_tree) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	if (strstr(request_tree, "..") != NULL) {
		ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}

	const pnode *node = find_node(dataset_of(request), request_tree);
	if (!node) {
		return json_error(request, HTTP_NOT_FOUND);
	}

	json_object *response_jobj = json_object_new_object();
	add_children(response_jobj, node);
	const char *response_str = json_object_to_json_string_ext(response_jobj, JSON_C_TO_STRING_PRETTY);
	ap_set_content_type(request, "application/json");
	ap_rputs(response_str, request);
	json_object_put(response_jobj);
	return OK;
}

/* ---- italiancaps handler ---- */
static int italiancaps_handler(request_rec *request) {
	if (!request->handler || strcmp(request->handler, "italiancaps")) {
		return DECLINED;
	}
	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "italiancaps is processing a request");

	const char *request_cap = strip_prefix(request, "/italiancaps");
	if (!request_cap) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	if (strstr(request_cap, "..") != NULL) {
		ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}
	if (request_cap[0] != '/' || strlen(request_cap + 1) != 5 || strspn(request_cap + 1, "0123456789") != 5) {
		return json_error(request, HTTP_NOT_FOUND);
	}

	const dataset *ds = dataset_of(request);
	const char *adjusted_path = ds ? apr_hash_get(ds->caps, request_cap + 1, 5) : NULL;
	if (!adjusted_path) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	json_object *response_jobj = json_object_new_object();
	json_object_object_add(response_jobj, "path", json_object_new_string(adjusted_path));
	const char *response_str = json_object_to_json_string_ext(response_jobj, JSON_C_TO_STRING_PLAIN | JSON_C_TO_STRING_NOSLASHESCAPE);
	ap_set_content_type(request, "application/json");
	ap_rputs(response_str, request);
	json_object_put(response_jobj);
	return OK;
}

static void positions_hooks(apr_pool_t *pool) {
	ap_hook_post_config(positions_post_config, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(positions_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(tree_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(italiancaps_handler, NULL, NULL, APR_HOOK_MIDDLE);
}

module AP_MODULE_DECLARE_DATA positions_ram_module = {
	STANDARD20_MODULE_STUFF,
	NULL,
	NULL,
	create_server_cfg,
	merge_server_cfg,
	positions_cmds,
	positions_hooks
};
