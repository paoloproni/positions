/* Experiment variant of mod_positions: every response body that does not
 * change is precompiled into one binary file (tools/build_index.c) that the
 * server maps into memory with mmap in post_config, in the Apache parent. The
 * mapping is shared by all children and backed by the page cache, so the data
 * is in memory once for the whole machine. A request is a lookup in the mapped
 * file and one write of the stored bytes. A graceful restart remaps the file;
 * a data update means rebuilding the file (bench-update does it) and
 * restarting gracefully.
 *
 * PositionsIndexFile names the file. PositionsDataRoot and PositionsPostalRoot
 * are accepted and ignored, so the shared benchmark configuration parses.
 *
 * Index version 2 (v3 data sets: names in several languages and coordinates)
 * stores one /positions body and one /tree body per language for every node.
 * The request's language is chosen once, for the requested place: the first
 * language of the Accept-Language header (primary subtags, header order, q
 * values ignored, the same parsing as the msgpack variant) that the place has,
 * else the place's first language. The stored body for that language is
 * written as it is. Version 1 files behave exactly as before. */

#include <string.h>
#include <stdlib.h>
#include <httpd.h>
#include <http_log.h>
#include <http_protocol.h>
#include <http_config.h>
#include <http_core.h>
#include <ap_config.h>
#include "apr_strings.h"
#include "apr_lib.h"
#include "apr_hash.h"
#include "apr_time.h"
#include "apr_file_info.h"
#include "apr_file_io.h"
#include "apr_mmap.h"
#include "../../tools/index_format.h"

module AP_MODULE_DECLARE_DATA positions_mmap_module;

typedef struct {
	const char *base;      /* start of the mapped file */
	const idx_node *nodes;
	uint64_t nnodes;
	const idx_cap *caps;
	uint64_t ncaps;
	int version;               /* 1 or 2 */
	const idx_header2 *hdr2;   /* version 2: language table */
	const idx_node2 *nodes2;   /* version 2: nodes */
} dataset;

#define MAX_LANGS 8

/* ---- server configuration ---- */
typedef struct {
	const char *index_file;
	const char *ignored_data_root;
	const char *ignored_postal_root;
	dataset *ds;
} positions_server_cfg;

static void *create_server_cfg(apr_pool_t *pool, server_rec *server) {
	return apr_pcalloc(pool, sizeof(positions_server_cfg));
}

static void *merge_server_cfg(apr_pool_t *pool, void *base_void, void *add_void) {
	positions_server_cfg *base = base_void;
	positions_server_cfg *add = add_void;
	positions_server_cfg *cfg = apr_pcalloc(pool, sizeof(positions_server_cfg));
	cfg->index_file = add->index_file ? add->index_file : base->index_file;
	return cfg;
}

static const char *set_index_file(cmd_parms *cmd, void *dummy, const char *arg) {
	positions_server_cfg *cfg = ap_get_module_config(cmd->server->module_config, &positions_mmap_module);
	cfg->index_file = arg;
	return NULL;
}

static const char *set_ignored(cmd_parms *cmd, void *dummy, const char *arg) {
	return NULL;
}

static const command_rec positions_cmds[] = {
	AP_INIT_TAKE1("PositionsIndexFile", set_index_file, NULL, RSRC_CONF,
		"Precompiled index file mapped with mmap"),
	AP_INIT_TAKE1("PositionsDataRoot", set_ignored, NULL, RSRC_CONF,
		"Accepted for compatibility, not used by the mmap variant"),
	AP_INIT_TAKE1("PositionsPostalRoot", set_ignored, NULL, RSRC_CONF,
		"Accepted for compatibility, not used by the mmap variant"),
	{NULL}
};

static dataset *dataset_of(const request_rec *request) {
	positions_server_cfg *cfg = ap_get_module_config(request->server->module_config, &positions_mmap_module);
	return cfg->ds;
}

/* ---- loading ---- */
static dataset *load_dataset(apr_pool_t *pconf, const char *fname, server_rec *s) {
	apr_time_t start = apr_time_now();
	apr_file_t *file;
	apr_finfo_t finfo;
	apr_mmap_t *mm;
	apr_status_t rv;

	rv = apr_file_open(&file, fname, APR_READ, APR_OS_DEFAULT, pconf);
	if (rv == APR_SUCCESS) rv = apr_file_info_get(&finfo, APR_FINFO_SIZE, file);
	if (rv == APR_SUCCESS) rv = apr_mmap_create(&mm, file, 0, (apr_size_t)finfo.size, APR_MMAP_READ, pconf);
	if (rv != APR_SUCCESS) {
		ap_log_error(APLOG_MARK, APLOG_ERR, rv, s, "positions_mmap: cannot map %s", fname);
		return NULL;
	}
	const char *base = mm->mm;
	const idx_header *hdr = (const idx_header *)base;
	if ((apr_size_t)finfo.size >= sizeof(idx_header2) && memcmp(base, IDX_MAGIC_2, 8) == 0) {
		const idx_header2 *h2 = (const idx_header2 *)base;
		if (h2->file_size != (uint64_t)finfo.size || h2->nlangs < 1 || h2->nlangs > IDX_MAX_LANGS) {
			ap_log_error(APLOG_MARK, APLOG_ERR, 0, s, "positions_mmap: %s is not a valid index file", fname);
			return NULL;
		}
		dataset *ds = apr_pcalloc(pconf, sizeof(dataset));
		ds->version = 2;
		ds->base = base;
		ds->hdr2 = h2;
		ds->nodes2 = (const idx_node2 *)(base + h2->nodes_off);
		ds->nnodes = h2->nnodes;
		ds->caps = (const idx_cap *)(base + h2->caps_off);
		ds->ncaps = h2->ncaps;
		ap_log_error(APLOG_MARK, APLOG_NOTICE, 0, s,
			"positions_mmap: mapped %s (version 2, %u languages): %" APR_UINT64_T_FMT " nodes, %" APR_UINT64_T_FMT
			" postal codes, %" APR_OFF_T_FMT " bytes in %" APR_TIME_T_FMT " ms",
			fname, h2->nlangs, ds->nnodes, ds->ncaps, finfo.size, apr_time_as_msec(apr_time_now() - start));
		return ds;
	}
	if ((apr_size_t)finfo.size < sizeof(idx_header) || memcmp(hdr->magic, IDX_MAGIC, 8) != 0
	    || hdr->file_size != (uint64_t)finfo.size) {
		ap_log_error(APLOG_MARK, APLOG_ERR, 0, s, "positions_mmap: %s is not a valid index file", fname);
		return NULL;
	}
	dataset *ds = apr_pcalloc(pconf, sizeof(dataset));
	ds->version = 1;
	ds->base = base;
	ds->nodes = (const idx_node *)(base + hdr->nodes_off);
	ds->nnodes = hdr->nnodes;
	ds->caps = (const idx_cap *)(base + hdr->caps_off);
	ds->ncaps = hdr->ncaps;
	ap_log_error(APLOG_MARK, APLOG_NOTICE, 0, s,
		"positions_mmap: mapped %s: %" APR_UINT64_T_FMT " nodes, %" APR_UINT64_T_FMT
		" postal codes, %" APR_OFF_T_FMT " bytes in %" APR_TIME_T_FMT " ms",
		fname, ds->nnodes, ds->ncaps, finfo.size, apr_time_as_msec(apr_time_now() - start));
	return ds;
}

static int positions_post_config(apr_pool_t *pconf, apr_pool_t *plog, apr_pool_t *ptemp, server_rec *s) {
	/* Apache reads the configuration twice at startup; map only on the real pass. */
	if (ap_state_query(AP_SQ_MAIN_STATE) == AP_SQ_MS_CREATE_PRE_CONFIG) {
		return OK;
	}
	apr_hash_t *loaded = apr_hash_make(ptemp);
	for (server_rec *sv = s; sv; sv = sv->next) {
		positions_server_cfg *cfg = ap_get_module_config(sv->module_config, &positions_mmap_module);
		if (!cfg->index_file) {
			continue;
		}
		dataset *ds = apr_hash_get(loaded, cfg->index_file, APR_HASH_KEY_STRING);
		if (!ds) {
			ds = load_dataset(pconf, cfg->index_file, s);
			if (ds) apr_hash_set(loaded, cfg->index_file, APR_HASH_KEY_STRING, ds);
		}
		cfg->ds = ds;
	}
	return OK;
}

/* ---- lookup ---- */
static const idx_node *child_named(const dataset *ds, const idx_node *node, const char *name, size_t len) {
	uint64_t lo = node->first_child, hi = node->first_child + node->nchildren;
	while (lo < hi) {
		uint64_t mid = lo + (hi - lo) / 2;
		const idx_node *c = &ds->nodes[mid];
		size_t min = c->name_len < len ? c->name_len : len;
		int cmp = memcmp(ds->base + c->name_off, name, min);
		if (cmp == 0) {
			cmp = (c->name_len > len) - (c->name_len < len);
		}
		if (cmp == 0) {
			return c;
		}
		if (cmp < 0) {
			lo = mid + 1;
		}
		else {
			hi = mid;
		}
	}
	return NULL;
}

/* Same path semantics as the ram variant: empty components and "." are
 * ignored; a non-empty path that does not start with "/" names a sibling of
 * the data root on disk and is not part of the dataset. */
static const idx_node *find_node(const dataset *ds, const char *path) {
	if (!ds || (*path && *path != '/')) {
		return NULL;
	}
	const idx_node *node = &ds->nodes[0];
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
			node = child_named(ds, node, s, len);
			if (!node) {
				return NULL;
			}
		}
		s += len;
	}
	return node;
}

/* ---- version 2: the same lookup over idx_node2, and the language choice ---- */
static const idx_node2 *child_named2(const dataset *ds, const idx_node2 *node, const char *name, size_t len) {
	uint64_t lo = node->first_child, hi = node->first_child + node->nchildren;
	while (lo < hi) {
		uint64_t mid = lo + (hi - lo) / 2;
		const idx_node2 *c = &ds->nodes2[mid];
		size_t min = c->name_len < len ? c->name_len : len;
		int cmp = memcmp(ds->base + c->name_off, name, min);
		if (cmp == 0) {
			cmp = (c->name_len > len) - (c->name_len < len);
		}
		if (cmp == 0) {
			return c;
		}
		if (cmp < 0) {
			lo = mid + 1;
		}
		else {
			hi = mid;
		}
	}
	return NULL;
}

static const idx_node2 *find_node2(const dataset *ds, const char *path) {
	if (*path && *path != '/') {
		return NULL;
	}
	const idx_node2 *node = &ds->nodes2[0];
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
			node = child_named2(ds, node, s, len);
			if (!node) {
				return NULL;
			}
		}
		s += len;
	}
	return node;
}

/* The language for the requested place: the first Accept-Language primary
 * subtag (header order, lowercased, q values and "*" ignored, at most
 * MAX_LANGS tags of up to 15 characters; the parsing of the msgpack variant)
 * that the place has, else the place's first language. */
static uint32_t pick_language(const request_rec *request, const dataset *ds, const idx_node2 *node) {
	const char *h = apr_table_get(request->headers_in, "Accept-Language");
	int ntags = 0;
	while (h && *h && ntags < MAX_LANGS) {
		while (*h == ' ' || *h == '\t' || *h == ',') h++;
		char tag[16];
		size_t k = 0;
		while (*h && *h != ',' && *h != ';' && *h != '-' && *h != ' ' && *h != '\t' && k < 15) {
			char c = *h++;
			tag[k++] = (char)apr_tolower(c);
		}
		while (*h && *h != ',') h++;   /* skip subtags and q values */
		if (k == 0 || (k == 1 && tag[0] == '*')) {
			continue;
		}
		tag[k] = 0;
		ntags++;
		for (uint32_t l = 0; l < ds->hdr2->nlangs; l++) {
			if ((node->lang_mask & (1u << l)) && strncmp(ds->hdr2->langs[l], tag, sizeof ds->hdr2->langs[l]) == 0) {
				return l;
			}
		}
	}
	return node->primary;
}

static const idx_cap *cap_named(const dataset *ds, uint32_t code) {
	uint64_t lo = 0, hi = ds->ncaps;
	while (lo < hi) {
		uint64_t mid = lo + (hi - lo) / 2;
		if (ds->caps[mid].code == code) {
			return &ds->caps[mid];
		}
		if (ds->caps[mid].code < code) {
			lo = mid + 1;
		}
		else {
			hi = mid;
		}
	}
	return NULL;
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

static const char *strip_prefix(const request_rec *request, const char *prefix) {
	size_t n = strlen(prefix);
	return strncmp(request->uri, prefix, n) == 0 ? request->uri + n : NULL;
}

/* Common checks, then the stored body: one write from the mapped file. */
static int serve(request_rec *request, const char *handler, const char *prefix, int want_tree) {
	if (!request->handler || strcmp(request->handler, handler)) {
		return DECLINED;
	}
	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "%s is processing a request", handler);
	const char *request_path = strip_prefix(request, prefix);
	if (!request_path) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	if (strstr(request_path, "..") != NULL) {
		ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}
	const dataset *ds = dataset_of(request);
	if (ds && ds->version == 2) {
		const idx_node2 *node2 = find_node2(ds, request_path);
		if (!node2) {
			return json_error(request, HTTP_NOT_FOUND);
		}
		uint32_t l = pick_language(request, ds, node2);
		ap_set_content_type(request, "application/json");
		if (want_tree) {
			ap_rwrite(ds->base + node2->tree_off[l], node2->tree_len[l], request);
		}
		else {
			apr_table_setn(request->headers_out, "Content-Length", apr_itoa(request->pool, node2->pos_len[l]));
			ap_rwrite(ds->base + node2->pos_off[l], node2->pos_len[l], request);
		}
		return OK;
	}
	const idx_node *node = find_node(ds, request_path);
	if (!node) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	ap_set_content_type(request, "application/json");
	if (want_tree) {
		ap_rwrite(ds->base + node->tree_off, node->tree_len, request);
	}
	else {
		apr_table_setn(request->headers_out, "Content-Length", apr_itoa(request->pool, node->pos_len));
		ap_rwrite(ds->base + node->pos_off, node->pos_len, request);
	}
	return OK;
}

static int positions_handler(request_rec *request) {
	return serve(request, "positions", "/positions", 0);
}

static int tree_handler(request_rec *request) {
	return serve(request, "tree", "/tree", 1);
}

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
		return json_error(request, HTTP_FORBIDDEN);
	}
	if (request_cap[0] != '/' || strlen(request_cap + 1) != 5 || strspn(request_cap + 1, "0123456789") != 5) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	const dataset *ds = dataset_of(request);
	const idx_cap *cap = ds ? cap_named(ds, (uint32_t)atoi(request_cap + 1)) : NULL;
	if (!cap) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	ap_set_content_type(request, "application/json");
	ap_rwrite(ds->base + cap->body_off, cap->body_len, request);
	return OK;
}

static void positions_hooks(apr_pool_t *pool) {
	ap_hook_post_config(positions_post_config, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(positions_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(tree_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(italiancaps_handler, NULL, NULL, APR_HOOK_MIDDLE);
}

module AP_MODULE_DECLARE_DATA positions_mmap_module = {
	STANDARD20_MODULE_STUFF,
	NULL,
	NULL,
	create_server_cfg,
	merge_server_cfg,
	positions_cmds,
	positions_hooks
};
