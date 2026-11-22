/* Experiment variant of mod_positions: the data is one MessagePack document
 * (tools/build_msgpack.c describes the layout) that the server maps into
 * memory with mmap in post_config, in the Apache parent, so all children share
 * the mapping. On each request the module decodes, with msgpack-c
 * (msgpack_unpack, into zones each thread reuses), only the nodes it needs, found through the offset
 * table stored in the document, and writes the JSON text itself:
 *  - /positions: the same text as brigade_put_json_string in mod_positions.c;
 *  - /tree: the same text as json-c with JSON_C_TO_STRING_PRETTY;
 *  - /italiancaps: the same text as json-c with
 *    JSON_C_TO_STRING_PLAIN | JSON_C_TO_STRING_NOSLASHESCAPE.
 *    On a format-2 file ("positions-msgpack/2"), where a postal code can
 *    belong to several places, the answer is {"paths":["/a/...","/b/..."]}:
 *    always a list, in the order stored in the file (sorted by path), no spaces.
 *
 * On a format-3 file ("positions-msgpack/3") every place has names in three
 * languages and coordinates. The name in an answer (the /positions strings,
 * the /tree keys) is the name in the first language of the Accept-Language
 * header that the place has (primary subtag, header order; q values are
 * ignored); without a usable header it is the place's first language. Every
 * object of a /tree answer gains two number members before its children:
 * "lat" and "lon", degrees with 4 decimals. /italiancaps is unchanged: paths
 * are identifiers, not names. Formats 1 and 2 behave exactly as before.
 * A graceful restart remaps the file; a data update means rebuilding the file
 * (or copying a prebuilt one) and restarting gracefully.
 *
 * PositionsMsgpackFile names the file. PositionsDataRoot and
 * PositionsPostalRoot are accepted and ignored, so the shared benchmark
 * configuration parses. */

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
#include <msgpack.h>

module AP_MODULE_DECLARE_DATA positions_msgpack_module;

#define FORMAT_NAME_1 "positions-msgpack/1"
#define FORMAT_NAME_2 "positions-msgpack/2"
#define FORMAT_NAME_3 "positions-msgpack/3"
#define MAX_LANGS 8
#define MAX_DEPTH 32

typedef struct {
	const char *base;          /* start of the mapped file */
	size_t size;
	const unsigned char *index;/* payload of the "index" bin */
	uint32_t nnodes;
	uint32_t ncaps;
	int format;                /* 1, 2 or 3 */
} dataset;

/* ---- server configuration ---- */
typedef struct {
	const char *file;
	dataset *ds;
} positions_server_cfg;

static void *create_server_cfg(apr_pool_t *pool, server_rec *server) {
	return apr_pcalloc(pool, sizeof(positions_server_cfg));
}

static void *merge_server_cfg(apr_pool_t *pool, void *base_void, void *add_void) {
	positions_server_cfg *base = base_void;
	positions_server_cfg *add = add_void;
	positions_server_cfg *cfg = apr_pcalloc(pool, sizeof(positions_server_cfg));
	cfg->file = add->file ? add->file : base->file;
	return cfg;
}

static const char *set_file(cmd_parms *cmd, void *dummy, const char *arg) {
	positions_server_cfg *cfg = ap_get_module_config(cmd->server->module_config, &positions_msgpack_module);
	cfg->file = arg;
	return NULL;
}

static const char *set_ignored(cmd_parms *cmd, void *dummy, const char *arg) {
	return NULL;
}

static const command_rec positions_cmds[] = {
	AP_INIT_TAKE1("PositionsMsgpackFile", set_file, NULL, RSRC_CONF,
		"MessagePack data file mapped with mmap"),
	AP_INIT_TAKE1("PositionsDataRoot", set_ignored, NULL, RSRC_CONF,
		"Accepted for compatibility, not used by the msgpack variant"),
	AP_INIT_TAKE1("PositionsPostalRoot", set_ignored, NULL, RSRC_CONF,
		"Accepted for compatibility, not used by the msgpack variant"),
	{NULL}
};

static dataset *dataset_of(const request_rec *request) {
	positions_server_cfg *cfg = ap_get_module_config(request->server->module_config, &positions_msgpack_module);
	return cfg->ds;
}

static uint32_t get_u32(const unsigned char *p) {
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int is_str(const msgpack_object *o, const char *s) {
	size_t n = strlen(s);
	return o->type == MSGPACK_OBJECT_STR && o->via.str.size == n && memcmp(o->via.str.ptr, s, n) == 0;
}

/* ---- loading: map the file, then decode only the first entries of the top map ---- */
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
		ap_log_error(APLOG_MARK, APLOG_ERR, rv, s, "positions_msgpack: cannot map %s", fname);
		return NULL;
	}
	const char *base = mm->mm;
	size_t size = (size_t)finfo.size;
	/* 0x84: fixmap with 4 entries, followed by "format", value, "index", bin. */
	if (size < 1 || (unsigned char)base[0] != 0x84) {
		ap_log_error(APLOG_MARK, APLOG_ERR, 0, s, "positions_msgpack: %s is not a positions MessagePack file", fname);
		return NULL;
	}
	msgpack_unpacked up;
	msgpack_unpacked_init(&up);
	size_t off = 1;
	msgpack_object items[4];
	int ok = 1;
	for (int i = 0; i < 4 && ok; i++) {
		ok = msgpack_unpack_next(&up, base, size, &off) == MSGPACK_UNPACK_SUCCESS;
		if (ok) items[i] = up.data;   /* strings and bins point into the mapping */
	}
	msgpack_unpacked_destroy(&up);
	int format = is_str(&items[1], FORMAT_NAME_1) ? 1 : is_str(&items[1], FORMAT_NAME_2) ? 2
	    : is_str(&items[1], FORMAT_NAME_3) ? 3 : 0;
	if (!ok || !is_str(&items[0], "format") || !format || !is_str(&items[2], "index")
	    || items[3].type != MSGPACK_OBJECT_BIN || items[3].via.bin.size < 8) {
		ap_log_error(APLOG_MARK, APLOG_ERR, 0, s, "positions_msgpack: %s has an unexpected header", fname);
		return NULL;
	}
	dataset *ds = apr_pcalloc(pconf, sizeof(dataset));
	ds->format = format;
	ds->base = base;
	ds->size = size;
	ds->index = (const unsigned char *)items[3].via.bin.ptr;
	ds->nnodes = get_u32(ds->index);
	ds->ncaps = get_u32(ds->index + 4);
	if (items[3].via.bin.size != 8 + 4 * (size_t)ds->nnodes + 8 * (size_t)ds->ncaps || ds->nnodes == 0) {
		ap_log_error(APLOG_MARK, APLOG_ERR, 0, s, "positions_msgpack: %s has an inconsistent index", fname);
		return NULL;
	}
	ap_log_error(APLOG_MARK, APLOG_NOTICE, 0, s,
		"positions_msgpack: mapped %s: %u nodes, %u postal codes, %" APR_SIZE_T_FMT " bytes in %" APR_TIME_T_FMT " ms",
		fname, ds->nnodes, ds->ncaps, ds->size, apr_time_as_msec(apr_time_now() - start));
	return ds;
}

static int positions_post_config(apr_pool_t *pconf, apr_pool_t *plog, apr_pool_t *ptemp, server_rec *s) {
	/* Apache reads the configuration twice at startup; map only on the real pass. */
	if (ap_state_query(AP_SQ_MAIN_STATE) == AP_SQ_MS_CREATE_PRE_CONFIG) {
		return OK;
	}
	apr_hash_t *loaded = apr_hash_make(ptemp);
	for (server_rec *sv = s; sv; sv = sv->next) {
		positions_server_cfg *cfg = ap_get_module_config(sv->module_config, &positions_msgpack_module);
		if (!cfg->file) {
			continue;
		}
		dataset *ds = apr_hash_get(loaded, cfg->file, APR_HASH_KEY_STRING);
		if (!ds) {
			ds = load_dataset(pconf, cfg->file, s);
			if (ds) apr_hash_set(loaded, cfg->file, APR_HASH_KEY_STRING, ds);
		}
		cfg->ds = ds;
	}
	return OK;
}

/* ---- per-request decoding ---- */
/* Every Apache thread keeps one msgpack-c zone per depth and reuses it for
 * every decode: the zone is cleared (its first chunk stays allocated) and the
 * node is decoded into it with msgpack_unpack. msgpack_unpack_next would free
 * and allocate an 8 KB zone at every decode; a /positions request decodes
 * about 40 nodes, so the allocator lock was taken about 80 times per request
 * by about 50 threads on 2 CPUs, and a thread preempted while holding it made
 * the others wait (the long p99). The decoded objects are the same. */
static __thread msgpack_zone *tls_zone[MAX_DEPTH];

typedef struct {
	const dataset *ds;
	msgpack_object obj[MAX_DEPTH];   /* one decoded object per depth */
} decoder;

/* Decodes the object at off into this thread's zone for depth. */
static int decode_at(int depth, const dataset *ds, size_t off, msgpack_object *out) {
	if (depth < 0 || depth >= MAX_DEPTH) {
		return -1;
	}
	msgpack_zone *z = tls_zone[depth];
	if (!z) {
		z = tls_zone[depth] = msgpack_zone_new(MSGPACK_ZONE_CHUNK_SIZE);
		if (!z) {
			return -1;
		}
	}
	else {
		msgpack_zone_clear(z);
	}
	msgpack_unpack_return rc = msgpack_unpack(ds->base, ds->size, &off, z, out);
	return rc == MSGPACK_UNPACK_SUCCESS || rc == MSGPACK_UNPACK_EXTRA_BYTES ? 0 : -1;
}

typedef struct {
	const char *name;                /* name in the first language (the slug) */
	size_t name_len;
	const msgpack_object *children;  /* array of child indices */
	uint32_t nchildren;
	const char *primary;             /* format 3: code of the first language */
	size_t primary_len;
	const msgpack_object *trans;     /* format 3: map language -> name */
	int64_t lat_e4, lon_e4;          /* format 3: degrees in 1/10000 */
	const msgpack_object *sorted;    /* format 3 "s": first-language names of the
	                                    children, sorted; s[i] is child min(c) + i */
	uint32_t nsorted;
} node_view;

/* The languages the request asks for: primary subtags of Accept-Language in
 * header order, lowercased, q values ignored. */
typedef struct {
	char tag[MAX_LANGS][16];
	size_t len[MAX_LANGS];
	int n;
} langprefs;

static void parse_languages(const request_rec *request, langprefs *lp) {
	lp->n = 0;
	const char *h = apr_table_get(request->headers_in, "Accept-Language");
	if (!h) {
		return;
	}
	while (*h && lp->n < MAX_LANGS) {
		while (*h == ' ' || *h == '\t' || *h == ',') h++;
		size_t k = 0;
		while (*h && *h != ',' && *h != ';' && *h != '-' && *h != ' ' && *h != '\t' && k < 15) {
			char c = *h++;
			lp->tag[lp->n][k++] = (char)apr_tolower(c);
		}
		while (*h && *h != ',') h++;   /* skip subtags and q values */
		if (k > 0 && !(k == 1 && lp->tag[lp->n][0] == '*')) {
			lp->tag[lp->n][k] = 0;
			lp->len[lp->n] = k;
			lp->n++;
		}
	}
}

/* The node's name in the first requested language it has, else its first language. */
static void pick_name(const node_view *v, const langprefs *lp, const char **name, size_t *len) {
	*name = v->name;
	*len = v->name_len;
	for (int i = 0; i < lp->n; i++) {
		if (v->primary && lp->len[i] == v->primary_len && memcmp(lp->tag[i], v->primary, v->primary_len) == 0) {
			return;   /* the first language wins for its own code */
		}
		if (!v->trans) {
			continue;
		}
		const msgpack_object *m = v->trans;
		for (uint32_t k = 0; k < m->via.map.size; k++) {
			const msgpack_object_kv *kv = &m->via.map.ptr[k];
			if (kv->key.type == MSGPACK_OBJECT_STR && kv->key.via.str.size == lp->len[i]
			    && memcmp(kv->key.via.str.ptr, lp->tag[i], lp->len[i]) == 0
			    && kv->val.type == MSGPACK_OBJECT_STR) {
				*name = kv->val.via.str.ptr;
				*len = kv->val.via.str.size;
				return;
			}
		}
	}
}

static void decoder_init(decoder *d, const dataset *ds) {
	d->ds = ds;
}

static void decoder_destroy(decoder *d) {
	/* nothing to free: the zones belong to the thread and are reused */
}

/* Decodes node idx into slot depth. Returns 0 on success. */
static int decode_node(decoder *d, int depth, uint32_t idx, node_view *v) {
	const dataset *ds = d->ds;
	if (depth >= MAX_DEPTH || idx >= ds->nnodes) {
		return -1;
	}
	size_t off = get_u32(ds->index + 8 + 4 * (size_t)idx);
	if (decode_at(depth, ds, off, &d->obj[depth]) != 0) {
		return -1;
	}
	const msgpack_object *o = &d->obj[depth];
	if (o->type != MSGPACK_OBJECT_MAP) {
		return -1;
	}
	memset(v, 0, sizeof *v);
	for (uint32_t i = 0; i < o->via.map.size; i++) {
		const msgpack_object_kv *kv = &o->via.map.ptr[i];
		if (kv->key.type != MSGPACK_OBJECT_STR || kv->key.via.str.size != 1) {
			continue;
		}
		switch (kv->key.via.str.ptr[0]) {
			case 'n':
				if (kv->val.type == MSGPACK_OBJECT_STR) {
					v->name = kv->val.via.str.ptr;
					v->name_len = kv->val.via.str.size;
				}
				break;
			case 'c':
				if (kv->val.type == MSGPACK_OBJECT_ARRAY) {
					v->children = kv->val.via.array.ptr;
					v->nchildren = kv->val.via.array.size;
				}
				break;
			case 'p':
				if (kv->val.type == MSGPACK_OBJECT_STR) {
					v->primary = kv->val.via.str.ptr;
					v->primary_len = kv->val.via.str.size;
				}
				break;
			case 't':
				if (kv->val.type == MSGPACK_OBJECT_MAP) {
					v->trans = &kv->val;
				}
				break;
			case 'a':
				v->lat_e4 = kv->val.type == MSGPACK_OBJECT_NEGATIVE_INTEGER ? kv->val.via.i64 : (int64_t)kv->val.via.u64;
				break;
			case 'o':
				v->lon_e4 = kv->val.type == MSGPACK_OBJECT_NEGATIVE_INTEGER ? kv->val.via.i64 : (int64_t)kv->val.via.u64;
				break;
			case 's':
				if (kv->val.type == MSGPACK_OBJECT_ARRAY) {
					v->sorted = kv->val.via.array.ptr;
					v->nsorted = kv->val.via.array.size;
				}
				break;
		}
	}
	return v->name ? 0 : -1;
}

static uint32_t child_index(const node_view *v, uint32_t i) {
	return (uint32_t)v->children[i].via.u64;
}

/* The children have contiguous indices sorted by name: binary search over them,
 * decoding each probed child to read its name. */
static int find_child(decoder *d, const node_view *parent, const char *name, size_t len, uint32_t *found) {
	if (parent->nchildren == 0) {
		return -1;
	}
	uint32_t first = child_index(parent, 0);
	for (uint32_t i = 1; i < parent->nchildren; i++) {
		uint32_t c = child_index(parent, i);
		if (c < first) first = c;
	}
	/* With "s", the same binary search over the children's names, without
	 * decoding the children: s[i] is the name of child node first + i. */
	int use_sorted = parent->sorted && parent->nsorted == parent->nchildren;
	uint32_t lo = first, hi = first + parent->nchildren;
	while (lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;
		node_view v;
		if (use_sorted) {
			const msgpack_object *o = &parent->sorted[mid - first];
			if (o->type != MSGPACK_OBJECT_STR) {
				return -1;
			}
			v.name = o->via.str.ptr;
			v.name_len = o->via.str.size;
		}
		else if (decode_node(d, 1, mid, &v) != 0) {
			return -1;
		}
		size_t min = v.name_len < len ? v.name_len : len;
		int cmp = memcmp(v.name, name, min);
		if (cmp == 0) {
			cmp = (v.name_len > len) - (v.name_len < len);
		}
		if (cmp == 0) {
			*found = mid;
			return 0;
		}
		if (cmp < 0) {
			lo = mid + 1;
		}
		else {
			hi = mid;
		}
	}
	return -1;
}

/* Same path semantics as the other variants: empty components and "." are
 * ignored; a non-empty path that does not start with "/" is not in the dataset. */
static int find_node(decoder *d, const char *path, uint32_t *found) {
	if (*path && *path != '/') {
		return -1;
	}
	uint32_t idx = 0;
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
			node_view parent;
			if (decode_node(d, 0, idx, &parent) != 0 || find_child(d, &parent, s, len, &idx) != 0) {
				return -1;
			}
		}
		s += len;
	}
	*found = idx;
	return 0;
}

/* ---- output buffer ---- */
typedef struct {
	apr_pool_t *pool;
	char *buf;
	size_t len, cap;
} outbuf;

static void out_put(outbuf *b, const char *data, size_t n) {
	if (b->len + n > b->cap) {
		size_t cap = b->cap ? b->cap : 4096;
		while (b->len + n > cap) cap *= 2;
		char *nb = apr_palloc(b->pool, cap);
		if (b->len) memcpy(nb, b->buf, b->len);
		b->buf = nb;
		b->cap = cap;
	}
	memcpy(b->buf + b->len, data, n);
	b->len += n;
}

static void out_puts(outbuf *b, const char *s) {
	out_put(b, s, strlen(s));
}

/* Escaping of brigade_put_json_string in mod_positions.c. */
static void put_positions_string(outbuf *b, const char *s, size_t n) {
	out_put(b, "\"", 1);
	size_t run = 0;
	for (size_t i = 0; i < n; i++) {
		unsigned char c = (unsigned char)s[i];
		if (c == '"' || c == '\\' || c < 0x20) {
			out_put(b, s + run, i - run);
			char esc[8];
			switch (c) {
				case '"':  strcpy(esc, "\\\""); break;
				case '\\': strcpy(esc, "\\\\"); break;
				case '\b': strcpy(esc, "\\b"); break;
				case '\f': strcpy(esc, "\\f"); break;
				case '\n': strcpy(esc, "\\n"); break;
				case '\r': strcpy(esc, "\\r"); break;
				case '\t': strcpy(esc, "\\t"); break;
				default:   apr_snprintf(esc, sizeof esc, "\\u%04x", c); break;
			}
			out_puts(b, esc);
			run = i + 1;
		}
	}
	out_put(b, s + run, n - run);
	out_put(b, "\"", 1);
}

/* Escaping of json-c's json_escape_str; slash_escape is 0 with JSON_C_TO_STRING_NOSLASHESCAPE. */
static void put_jsonc_string(outbuf *b, const char *s, size_t n, int slash_escape) {
	static const char hex[] = "0123456789abcdef";
	out_put(b, "\"", 1);
	size_t run = 0;
	for (size_t i = 0; i < n; i++) {
		unsigned char c = (unsigned char)s[i];
		const char *esc = NULL;
		char u[7];
		switch (c) {
			case '\b': esc = "\\b"; break;
			case '\n': esc = "\\n"; break;
			case '\r': esc = "\\r"; break;
			case '\t': esc = "\\t"; break;
			case '\f': esc = "\\f"; break;
			case '"':  esc = "\\\""; break;
			case '\\': esc = "\\\\"; break;
			case '/':  esc = slash_escape ? "\\/" : NULL; break;
			default:
				if (c < ' ') {
					u[0] = '\\'; u[1] = 'u'; u[2] = '0'; u[3] = '0';
					u[4] = hex[c >> 4]; u[5] = hex[c & 0xf]; u[6] = '\0';
					esc = u;
				}
		}
		if (esc) {
			out_put(b, s + run, i - run);
			out_puts(b, esc);
			run = i + 1;
		}
	}
	out_put(b, s + run, n - run);
	out_put(b, "\"", 1);
}

static void indent(outbuf *b, int level) {
	static const char spaces[] = "                                                                ";
	size_t n = (size_t)level * 2;
	while (n > 0) {
		size_t k = n < sizeof spaces - 1 ? n : sizeof spaces - 1;
		out_put(b, spaces, k);
		n -= k;
	}
}

/* "lat":44.4184 style: degrees with exactly 4 decimals from 1/10000 units. */
static void put_coord(outbuf *b, const char *key, int64_t e4) {
	char buf[48];
	int64_t v = e4 < 0 ? -e4 : e4;
	int n = apr_snprintf(buf, sizeof buf, "\"%s\":%s%" APR_INT64_T_FMT ".%04" APR_INT64_T_FMT,
		key, e4 < 0 ? "-" : "", v / 10000, v % 10000);
	out_put(b, buf, (size_t)n);
}

/* json-c JSON_C_TO_STRING_PRETTY output of an object whose members are the
 * children of the node decoded at depth, recursively. On format 3 every object
 * starts with the place's "lat" and "lon", and the keys are localized names. */
static int put_tree(decoder *d, const node_view *node, const langprefs *lp, int depth, int level, outbuf *b) {
	int members = 0;
	out_puts(b, "{\n");
	if (d->ds->format >= 3) {
		indent(b, level + 1);
		put_coord(b, "lat", node->lat_e4);
		out_puts(b, ",\n");
		indent(b, level + 1);
		put_coord(b, "lon", node->lon_e4);
		members = 2;
	}
	for (uint32_t i = 0; i < node->nchildren; i++) {
		node_view child;
		if (decode_node(d, depth + 1, child_index(node, i), &child) != 0) {
			return -1;
		}
		if (members++ > 0) {
			out_puts(b, ",\n");
		}
		indent(b, level + 1);
		const char *name = child.name;
		size_t name_len = child.name_len;
		if (d->ds->format >= 3) {
			pick_name(&child, lp, &name, &name_len);
		}
		put_jsonc_string(b, name, name_len, 1);
		out_put(b, ":", 1);
		if (put_tree(d, &child, lp, depth + 1, level + 1, b) != 0) {
			return -1;
		}
	}
	if (members > 0) {
		out_puts(b, "\n");
	}
	indent(b, level);
	out_puts(b, "}");
	return 0;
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

static int send_body(request_rec *request, outbuf *b) {
	ap_set_content_type(request, "application/json");
	apr_table_setn(request->headers_out, "Content-Length", apr_off_t_toa(request->pool, (apr_off_t)b->len));
	ap_rwrite(b->buf, (int)b->len, request);
	return OK;
}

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
	if (!ds) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	decoder d;
	decoder_init(&d, ds);
	langprefs lp;
	lp.n = 0;
	if (ds->format >= 3) {
		parse_languages(request, &lp);
	}
	uint32_t idx;
	node_view node;
	int rc = HTTP_NOT_FOUND;
	if (find_node(&d, request_path, &idx) == 0 && decode_node(&d, 0, idx, &node) == 0) {
		outbuf b = {request->pool, NULL, 0, 0};
		rc = OK;
		if (want_tree) {
			if (put_tree(&d, &node, &lp, 0, 0, &b) != 0) rc = HTTP_INTERNAL_SERVER_ERROR;
		}
		else if (lp.n == 0 && node.sorted && node.nsorted == node.nchildren) {
			/* No usable Accept-Language: every child answers with its first
			 * language name, which "s" holds; no child needs decoding. */
			uint32_t first = node.nchildren ? child_index(&node, 0) : 0;
			for (uint32_t i = 1; i < node.nchildren; i++) {
				uint32_t c = child_index(&node, i);
				if (c < first) first = c;
			}
			out_put(&b, "[", 1);
			for (uint32_t i = 0; i < node.nchildren && rc == OK; i++) {
				uint32_t k = child_index(&node, i) - first;
				const msgpack_object *o = k < node.nsorted ? &node.sorted[k] : NULL;
				if (!o || o->type != MSGPACK_OBJECT_STR) {
					rc = HTTP_INTERNAL_SERVER_ERROR;
					break;
				}
				if (i > 0) out_put(&b, ", ", 2);
				put_positions_string(&b, o->via.str.ptr, o->via.str.size);
			}
			out_put(&b, "]", 1);
		}
		else {
			out_put(&b, "[", 1);
			for (uint32_t i = 0; i < node.nchildren && rc == OK; i++) {
				node_view child;
				if (decode_node(&d, 1, child_index(&node, i), &child) != 0) {
					rc = HTTP_INTERNAL_SERVER_ERROR;
					break;
				}
				if (i > 0) out_put(&b, ", ", 2);
				const char *name = child.name;
				size_t name_len = child.name_len;
				if (ds->format >= 3) {
					pick_name(&child, &lp, &name, &name_len);
				}
				put_positions_string(&b, name, name_len);
			}
			out_put(&b, "]", 1);
		}
		if (rc == OK) {
			decoder_destroy(&d);
			return send_body(request, &b);
		}
	}
	decoder_destroy(&d);
	return json_error(request, rc);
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
		ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}
	if (request_cap[0] != '/' || strlen(request_cap + 1) != 5 || strspn(request_cap + 1, "0123456789") != 5) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	const dataset *ds = dataset_of(request);
	if (!ds) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	uint32_t code = (uint32_t)atoi(request_cap + 1);
	const unsigned char *table = ds->index + 8 + 4 * (size_t)ds->nnodes;
	uint32_t lo = 0, hi = ds->ncaps;
	while (lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;
		uint32_t c = get_u32(table + 8 * (size_t)mid);
		if (c == code) {
			struct { msgpack_object data; } up;   /* decoded into this thread's zone */
			size_t off = get_u32(table + 8 * (size_t)mid + 4);
			if (decode_at(0, ds, off, &up.data) != 0
			    || (up.data.type != MSGPACK_OBJECT_STR && up.data.type != MSGPACK_OBJECT_ARRAY)) {
				return json_error(request, HTTP_INTERNAL_SERVER_ERROR);
			}
			outbuf b = {request->pool, NULL, 0, 0};
			if (up.data.type == MSGPACK_OBJECT_STR) {
				/* format 1: one place */
				out_puts(&b, "{\"path\":");
				put_jsonc_string(&b, up.data.via.str.ptr, up.data.via.str.size, 0);
				out_puts(&b, "}");
			}
			else {
				/* format 2: a list of places */
				out_puts(&b, "{\"paths\":[");
				for (uint32_t i = 0; i < up.data.via.array.size; i++) {
					const msgpack_object *o = &up.data.via.array.ptr[i];
					if (o->type != MSGPACK_OBJECT_STR) {
						return json_error(request, HTTP_INTERNAL_SERVER_ERROR);
					}
					if (i > 0) out_put(&b, ",", 1);
					put_jsonc_string(&b, o->via.str.ptr, o->via.str.size, 0);
				}
				out_puts(&b, "]}");
			}
			return send_body(request, &b);
		}
		if (c < code) {
			lo = mid + 1;
		}
		else {
			hi = mid;
		}
	}
	return json_error(request, HTTP_NOT_FOUND);
}

static void positions_hooks(apr_pool_t *pool) {
	ap_hook_post_config(positions_post_config, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(positions_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(tree_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(italiancaps_handler, NULL, NULL, APR_HOOK_MIDDLE);
}

module AP_MODULE_DECLARE_DATA positions_msgpack_module = {
	STANDARD20_MODULE_STUFF,
	NULL,
	NULL,
	create_server_cfg,
	merge_server_cfg,
	positions_cmds,
	positions_hooks
};
