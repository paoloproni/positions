/* Single Apache module serving /positions, /tree and /italiancaps.
 *
 * The data is one MessagePack document (build_msgpack.c describes the layout
 * and builds it from the directories) that the server maps into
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

module AP_MODULE_DECLARE_DATA positions_module;

#define FORMAT_NAME_1 "positions-msgpack/1"
#define FORMAT_NAME_2 "positions-msgpack/2"
#define FORMAT_NAME_3 "positions-msgpack/3"
#define MAX_LANGS 8
#define MAX_DEPTH 32

/* One country of the "countries" map of the file: ISO 3166-1 alpha-2 code in
 * capital letters -> index of the country's node. The codes come from the
 * country-code metadata file in each country directory, read by
 * build_msgpack.c; the module knows no country. */
typedef struct {
	char code[3];
	uint32_t idx;
} country;

typedef struct {
	const char *base;          /* start of the mapped file */
	size_t size;
	const unsigned char *index;/* payload of the "index" bin */
	uint32_t nnodes;
	uint32_t ncaps;
	int format;                /* 1, 2 or 3 */
	country *countries;
	uint32_t ncountries;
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
	positions_server_cfg *cfg = ap_get_module_config(cmd->server->module_config, &positions_module);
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
		"Accepted for compatibility, not used by this module"),
	AP_INIT_TAKE1("PositionsPostalRoot", set_ignored, NULL, RSRC_CONF,
		"Accepted for compatibility, not used by this module"),
	{NULL}
};

static dataset *dataset_of(const request_rec *request) {
	positions_server_cfg *cfg = ap_get_module_config(request->server->module_config, &positions_module);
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
	/* 0x84/0x85: fixmap with 4 or 5 entries: "format", value, an optional
	 * "countries" map, then "index", bin. */
	if (size < 1 || ((unsigned char)base[0] != 0x84 && (unsigned char)base[0] != 0x85)) {
		ap_log_error(APLOG_MARK, APLOG_ERR, 0, s, "positions_msgpack: %s is not a positions MessagePack file", fname);
		return NULL;
	}
	dataset *ds = apr_pcalloc(pconf, sizeof(dataset));
	msgpack_unpacked up;
	msgpack_unpacked_init(&up);
	size_t off = 1;
	/* items[0..3]: "format", value, "index", bin. The countries map, when
	 * present, is copied right away: its object lives in the unpacker's zone. */
	msgpack_object items[4];
	int ok = 1, i = 0;
	while (i < 4 && ok) {
		ok = msgpack_unpack_next(&up, base, size, &off) == MSGPACK_UNPACK_SUCCESS;
		if (!ok) break;
		if (i == 2 && is_str(&up.data, "countries")) {
			ok = msgpack_unpack_next(&up, base, size, &off) == MSGPACK_UNPACK_SUCCESS
			    && up.data.type == MSGPACK_OBJECT_MAP;
			if (ok) {
				const msgpack_object_map *m = &up.data.via.map;
				ds->countries = apr_pcalloc(pconf, (m->size ? m->size : 1) * sizeof(country));
				for (uint32_t k = 0; k < m->size; k++) {
					const msgpack_object_kv *kv = &m->ptr[k];
					if (kv->key.type != MSGPACK_OBJECT_STR || kv->key.via.str.size != 2
					    || kv->val.type != MSGPACK_OBJECT_POSITIVE_INTEGER) {
						continue;
					}
					memcpy(ds->countries[ds->ncountries].code, kv->key.via.str.ptr, 2);
					ds->countries[ds->ncountries].idx = (uint32_t)kv->val.via.u64;
					ds->ncountries++;
				}
			}
			continue;   /* the next item is "index" */
		}
		items[i++] = up.data;   /* strings and bins point into the mapping */
	}
	msgpack_unpacked_destroy(&up);
	int format = is_str(&items[1], FORMAT_NAME_1) ? 1 : is_str(&items[1], FORMAT_NAME_2) ? 2
	    : is_str(&items[1], FORMAT_NAME_3) ? 3 : 0;
	if (!ok || !is_str(&items[0], "format") || !format || !is_str(&items[2], "index")
	    || items[3].type != MSGPACK_OBJECT_BIN || items[3].via.bin.size < 8) {
		ap_log_error(APLOG_MARK, APLOG_ERR, 0, s, "positions_msgpack: %s has an unexpected header", fname);
		return NULL;
	}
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
		positions_server_cfg *cfg = ap_get_module_config(sv->module_config, &positions_module);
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
	const char *mname;               /* "m": official name */
	size_t mname_len;
	const char *mlang;               /* "g": language of "m" */
	size_t mlang_len;
	const msgpack_object *mnames;    /* "w": map language -> the other names */
	const char *mid;                 /* "i": identifier */
	size_t mid_len;
	const msgpack_object *roles;     /* "r": [[type, code], ...], highest level first */
	uint32_t nroles;
	const msgpack_object *levels;    /* "l": country nodes, types per position */
	uint32_t nlevels;
	const char *postal;              /* "z": the postal codes, joined with "," */
	size_t postal_len;
	const unsigned char *bycode;     /* "q": country nodes, bin, code -> paths */
	size_t bycode_len;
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
			case 'm':
				if (kv->val.type == MSGPACK_OBJECT_STR) {
					v->mname = kv->val.via.str.ptr;
					v->mname_len = kv->val.via.str.size;
				}
				break;
			case 'g':
				if (kv->val.type == MSGPACK_OBJECT_STR) {
					v->mlang = kv->val.via.str.ptr;
					v->mlang_len = kv->val.via.str.size;
				}
				break;
			case 'w':
				if (kv->val.type == MSGPACK_OBJECT_MAP) {
					v->mnames = &kv->val;
				}
				break;
			case 'i':
				if (kv->val.type == MSGPACK_OBJECT_STR) {
					v->mid = kv->val.via.str.ptr;
					v->mid_len = kv->val.via.str.size;
				}
				break;
			case 'r':
				if (kv->val.type == MSGPACK_OBJECT_ARRAY) {
					v->roles = kv->val.via.array.ptr;
					v->nroles = kv->val.via.array.size;
				}
				break;
			case 'z':
				if (kv->val.type == MSGPACK_OBJECT_STR) {
					v->postal = kv->val.via.str.ptr;
					v->postal_len = kv->val.via.str.size;
				}
				break;
			case 'q':
				if (kv->val.type == MSGPACK_OBJECT_BIN) {
					v->bycode = (const unsigned char *)kv->val.via.bin.ptr;
					v->bycode_len = kv->val.via.bin.size;
				}
				break;
			case 'l':
				if (kv->val.type == MSGPACK_OBJECT_ARRAY) {
					v->levels = kv->val.via.array.ptr;
					v->nlevels = kv->val.via.array.size;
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
static int find_node_from(decoder *d, const char *path, uint32_t start, uint32_t *found) {
	if (*path && *path != '/') {
		return -1;
	}
	uint32_t idx = start;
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

static int find_node(decoder *d, const char *path, uint32_t *found) {
	return find_node_from(d, path, 0, found);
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

/* The /positions array of a node: the same bytes as before the refactor.
 * Returns OK or HTTP_INTERNAL_SERVER_ERROR. */
static int put_positions(decoder *d, const node_view *node, const langprefs *lp, outbuf *b) {
	int rc = OK;
	if (lp->n == 0 && node->sorted && node->nsorted == node->nchildren) {
		/* No usable Accept-Language: every child answers with its first
		 * language name, which "s" holds; no child needs decoding. */
		uint32_t first = node->nchildren ? child_index(node, 0) : 0;
		for (uint32_t i = 1; i < node->nchildren; i++) {
			uint32_t c = child_index(node, i);
			if (c < first) first = c;
		}
		out_put(b, "[", 1);
		for (uint32_t i = 0; i < node->nchildren && rc == OK; i++) {
			uint32_t k = child_index(node, i) - first;
			const msgpack_object *o = k < node->nsorted ? &node->sorted[k] : NULL;
			if (!o || o->type != MSGPACK_OBJECT_STR) {
				rc = HTTP_INTERNAL_SERVER_ERROR;
				break;
			}
			if (i > 0) out_put(b, ", ", 2);
			put_positions_string(b, o->via.str.ptr, o->via.str.size);
		}
		out_put(b, "]", 1);
	}
	else {
		out_put(b, "[", 1);
		for (uint32_t i = 0; i < node->nchildren && rc == OK; i++) {
			node_view child;
			if (decode_node(d, 1, child_index(node, i), &child) != 0) {
				rc = HTTP_INTERNAL_SERVER_ERROR;
				break;
			}
			if (i > 0) out_put(b, ", ", 2);
			const char *name = child.name;
			size_t name_len = child.name_len;
			if (d->ds->format >= 3) {
				pick_name(&child, lp, &name, &name_len);
			}
			put_positions_string(b, name, name_len);
		}
		out_put(b, "]", 1);
	}
	return rc;
}

/* ---- JSON error responses (same as the disk version) ---- */
static int json_error(request_rec *request, int status) {
	const char *code;
	switch (status) {
		case HTTP_NOT_FOUND:          code = "not_found"; break;
		case HTTP_FORBIDDEN:          code = "forbidden"; break;
		case HTTP_METHOD_NOT_ALLOWED: code = "method_not_allowed"; break;
		case HTTP_BAD_REQUEST:        code = "bad_request"; break;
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
		else {
			rc = put_positions(&d, &node, &lp, &b);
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

/* ---- postal codes: the "q" bin of a country node ----
 * Returns the array of paths (relative to the country) of the places a postal
 * code covers, or NULL. The country node is decoded into slot 2 and the
 * entries into the last zone slot: callers may then walk the tree with slots
 * 0, 1 and 3 while the returned array stays valid. */
static const msgpack_object *postal_lookup(decoder *d, uint32_t country_idx, const char *code, size_t code_len,
                                           node_view *country_node) {
	static __thread msgpack_object found;
	if (decode_node(d, 2, country_idx, country_node) != 0 || !country_node->bycode || country_node->bycode_len < 4) {
		return NULL;
	}
	/* binary search over the sorted entries [code, [paths]] of the bin */
	const unsigned char *q = country_node->bycode;
	size_t qlen = country_node->bycode_len;
	uint32_t count = get_u32(q);
	uint32_t lo = 0, hi = count;
	if (4 + 4 * (size_t)count > qlen) hi = 0;
	while (lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;
		size_t off = get_u32(q + 4 + 4 * (size_t)mid);
		msgpack_zone *z = tls_zone[MAX_DEPTH - 1];
		if (!z) z = tls_zone[MAX_DEPTH - 1] = msgpack_zone_new(MSGPACK_ZONE_CHUNK_SIZE);
		else msgpack_zone_clear(z);
		msgpack_object e;
		msgpack_unpack_return ur = z && off < qlen
		    ? msgpack_unpack((const char *)q, qlen, &off, z, &e) : MSGPACK_UNPACK_PARSE_ERROR;
		if ((ur != MSGPACK_UNPACK_SUCCESS && ur != MSGPACK_UNPACK_EXTRA_BYTES) || e.type != MSGPACK_OBJECT_ARRAY
		    || e.via.array.size != 2
		    || e.via.array.ptr[0].type != MSGPACK_OBJECT_STR || e.via.array.ptr[1].type != MSGPACK_OBJECT_ARRAY) {
			return NULL;
		}
		const msgpack_object_str *k = &e.via.array.ptr[0].via.str;
		size_t min = k->size < code_len ? k->size : code_len;
		int cmp = memcmp(k->ptr, code, min);
		if (cmp == 0) cmp = (k->size > code_len) - (k->size < code_len);
		if (cmp == 0) {
			found = e.via.array.ptr[1];   /* its items live in the last zone until the next search */
			return &found;
		}
		if (cmp < 0) lo = mid + 1;
		else hi = mid;
	}
	return NULL;
}

/* ---- /italiancaps: deprecated alias of /v1/postal/IT ----
 * /italiancaps/<5 digits> answers from the same data as /v1/postal/IT/<code>
 * (the "postal:" lines of the metadata files, the "q" entry of the country
 * node with code IT), in its old shape: {"path":"/italy/..."} for a code of
 * one place, {"paths":[...]} for a code of several places, the paths starting
 * at the data root as before. Any other code is 404, as before. Every answer,
 * errors included, carries
 *   Deprecation: @<unix time>                 (RFC 9745)
 *   Link: </v1/postal/IT/<code>>; rel="successor-version"   (RFC 5829)
 * The Link is given when the last piece of the URL has only letters and
 * digits; there is no Sunset header (RFC 8594) because no retirement date is
 * set. The "caps" entry of the file (from /cap) is no longer read. */
#define ITALIANCAPS_DEPRECATION "@1795132800"   /* 2026-11-20T00:00:00Z */

static void italiancaps_headers(request_rec *request, const char *tail) {
	apr_table_setn(request->headers_out, "Deprecation", ITALIANCAPS_DEPRECATION);
	if (tail && tail[0] == '/' && tail[1]) {
		const char *p = tail + 1;
		while (*p && apr_isalnum(*p)) p++;
		if (!*p) {
			apr_table_setn(request->headers_out, "Link",
				apr_psprintf(request->pool, "</v1/postal/IT/%s>; rel=\"successor-version\"", tail + 1));
		}
	}
}

static int italiancaps_handler(request_rec *request) {
	if (!request->handler || strcmp(request->handler, "italiancaps")) {
		return DECLINED;
	}
	const char *request_cap = strip_prefix(request, "/italiancaps");
	italiancaps_headers(request, request_cap);
	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "italiancaps is processing a request");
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
	uint32_t country_idx = 0;
	int known = 0;
	for (uint32_t i = 0; i < ds->ncountries; i++) {
		if (memcmp(ds->countries[i].code, "IT", 2) == 0) {
			country_idx = ds->countries[i].idx;
			known = 1;
			break;
		}
	}
	if (!known) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	decoder d;
	decoder_init(&d, ds);
	node_view country_node;
	const msgpack_object *paths = postal_lookup(&d, country_idx, request_cap + 1, 5, &country_node);
	if (!paths || paths->via.array.size == 0) {
		decoder_destroy(&d);
		return json_error(request, HTTP_NOT_FOUND);
	}
	/* the old paths start at the data root: "/" + the country directory + the path */
	outbuf b = {request->pool, NULL, 0, 0};
	uint32_t n = paths->via.array.size;
	out_puts(&b, n == 1 ? "{\"path\":" : "{\"paths\":[");
	for (uint32_t i = 0; i < n; i++) {
		const msgpack_object *o = &paths->via.array.ptr[i];
		if (o->type != MSGPACK_OBJECT_STR) {
			decoder_destroy(&d);
			return json_error(request, HTTP_INTERNAL_SERVER_ERROR);
		}
		char *full = apr_pstrcat(request->pool, "/", apr_pstrmemdup(request->pool, country_node.name, country_node.name_len),
			apr_pstrmemdup(request->pool, o->via.str.ptr, o->via.str.size), NULL);
		if (i > 0) out_put(&b, ",", 1);
		put_jsonc_string(&b, full, strlen(full), 0);
	}
	out_puts(&b, n == 1 ? "}" : "]}");
	decoder_destroy(&d);
	return send_body(request, &b);
}


/* ---- /v1: country answers under an ISO 3166-1 alpha-2 code ----
 * A position is the number of a piece of the path after /v1: the country code
 * is position 1, the next piece position 2, and so on (empty pieces and "."
 * are skipped, as on the old endpoints).
 *
 * GET /v1/<CC>/<path> answers with one node:
 * GET /v1/postal/<CC>/<code> answers with the places a postal code covers:
 *   {"country":"<CC>","postal_code":"<code>","places_count":<n>,
 *    "places":[{"path":"/tirol/...", <the node fields>}, ...]}
 * A place gives its postal codes in the "postal_codes" field of its own
 * answer. An unknown code is 404; "meta" and the children queries do not
 * apply to this endpoint.
 *
 *   {"key":<directory name>,"id":<identifier or null>,"name":<official name or null>,"position":<n>,
 *    "type":<type or null>,"code":<code or null>,
 *    "other_roles":[{"type":..,"code":..},...],"children_count":<n>}
 * A country node adds "levels": {"<position>":[types], ...}. A node with
 * several roles answers with its highest role (the first of the file) and
 * lists the others in other_roles, in file order.
 *
 * GET /v1/children/<CC>/<path> lists the children of the same node, sorted by
 * directory name: {"limit":L,"offset":O,"children_count":N,"children":[nodes]}.
 * limit (default 100, at most 1000) and offset (default 0) must be decimal
 * digits; anything else is 400 bad_request.
 *
 * meta=<position>,<type> (repeatable) checks that the piece at that position
 * has a role of that type; otherwise, or when the position does not exist or
 * the value is malformed, the answer is 404 not_found. On /v1/<CC>/<path>, a
 * meta on the last piece also picks the role the node answers with.
 *
 * The country code is resolved through the "countries" map of the data file
 * (from the country-code metadata file of each country directory); types,
 * roles, codes and levels come from the "m", "r" and "l" node keys that
 * build_msgpack.c writes from the metadata files. Every answer, errors
 * included, carries Access-Control-Allow-Origin: *. */
#define V1_MAX_META 16
#define V1_DEFAULT_LIMIT 100
#define V1_MAX_LIMIT 1000

typedef struct {
	int pos;
	const char *type;
	size_t type_len;
} v1meta;

typedef struct {
	v1meta meta[V1_MAX_META];
	int nmeta;
	int meta_bad;     /* malformed meta -> 404 */
	int bad;          /* malformed limit or offset -> 400 */
	uint64_t limit, offset;
	int has_limit, has_offset;
} v1query;

/* Decimal digits only, saturating at UINT32_MAX. Returns 0 on success. */
static int parse_count(const char *v, uint64_t *out) {
	if (!*v) {
		return -1;
	}
	uint64_t n = 0;
	for (const char *p = v; *p; p++) {
		if (*p < '0' || *p > '9') {
			return -1;
		}
		n = n * 10 + (uint64_t)(*p - '0');
		if (n > UINT32_MAX) n = UINT32_MAX;
	}
	*out = n;
	return 0;
}

static void parse_v1_query(request_rec *request, v1query *q) {
	memset(q, 0, sizeof *q);
	q->limit = V1_DEFAULT_LIMIT;
	if (!request->args) {
		return;
	}
	char *args = apr_pstrdup(request->pool, request->args), *last = NULL;
	for (char *pair = apr_strtok(args, "&", &last); pair; pair = apr_strtok(NULL, "&", &last)) {
		char *val = strchr(pair, '=');
		if (val) *val++ = 0;
		else val = "";
		int is_meta = !strcmp(pair, "meta"), is_limit = !strcmp(pair, "limit"), is_offset = !strcmp(pair, "offset");
		if (!is_meta && !is_limit && !is_offset) {
			continue;
		}
		int unescaped = ap_unescape_url(val) == OK;
		if (is_meta) {
			char *comma = unescaped ? strchr(val, ',') : NULL;
			uint64_t pos;
			if (!comma || q->nmeta == V1_MAX_META) {
				q->meta_bad = 1;
				continue;
			}
			*comma = 0;
			if (parse_count(val, &pos) != 0 || pos == 0 || pos > MAX_DEPTH || !comma[1]) {
				q->meta_bad = 1;
				continue;
			}
			q->meta[q->nmeta].pos = (int)pos;
			q->meta[q->nmeta].type = comma + 1;
			q->meta[q->nmeta].type_len = strlen(comma + 1);
			q->nmeta++;
		}
		else {
			uint64_t n;
			int *has = is_limit ? &q->has_limit : &q->has_offset;
			if (*has) {
				continue;   /* the first value counts */
			}
			*has = 1;
			if (!unescaped || parse_count(val, &n) != 0) {
				q->bad = 1;
				continue;
			}
			if (is_limit) q->limit = n > V1_MAX_LIMIT ? V1_MAX_LIMIT : n;
			else q->offset = n;
		}
	}
}

static int role_str(const msgpack_object *role, int k, const char **s, size_t *n) {
	if (role->type != MSGPACK_OBJECT_ARRAY || role->via.array.size != 2
	    || role->via.array.ptr[k].type != MSGPACK_OBJECT_STR) {
		return -1;
	}
	*s = role->via.array.ptr[k].via.str.ptr;
	*n = role->via.array.ptr[k].via.str.size;
	return 0;
}

/* Index of the role of the given type, or -1. */
static int find_role(const node_view *v, const char *type, size_t len) {
	for (uint32_t i = 0; i < v->nroles; i++) {
		const char *t;
		size_t n;
		if (role_str(&v->roles[i], 0, &t, &n) == 0 && n == len && memcmp(t, type, len) == 0) {
			return (int)i;
		}
	}
	return -1;
}

static void put_str_or_null(outbuf *b, const char *s, size_t n) {
	if (s) put_jsonc_string(b, s, n, 0);
	else out_puts(b, "null");
}

/* ---- names in several languages: Accept-Language (RFC 9110, 12.5.4) ----
 * The language ranges of the header, sorted by q value (highest first, header
 * order among equal q values); q=0 ranges are dropped. A range is compared by
 * its primary subtag, lower case: "de-AT" asks for "de". "*" asks for any
 * language: the place's own name. A place answers with the name of the first
 * range it has a name in; without a match, with its own name ("name" of the
 * metadata file, in the language "language"). */
#define V1_MAX_LANGS 16

typedef struct {
	char tag[V1_MAX_LANGS][9];
	size_t len[V1_MAX_LANGS];
	int n;
} v1langs;

static void parse_accept_language(const request_rec *request, v1langs *lp) {
	int qv[V1_MAX_LANGS];
	lp->n = 0;
	const char *h = apr_table_get(request->headers_in, "Accept-Language");
	while (h && *h && lp->n < V1_MAX_LANGS) {
		while (*h == ' ' || *h == '\t' || *h == ',') h++;
		if (!*h) break;
		char tag[9];
		size_t k = 0;
		int ok = 1;
		while (*h && *h != ',' && *h != ';' && *h != '-' && *h != ' ' && *h != '\t') {
			if (k < 8 && (apr_isalpha(*h) || *h == '*')) tag[k++] = (char)apr_tolower(*h);
			else ok = 0;
			h++;
		}
		while (*h && *h != ',' && *h != ';') h++;   /* the other subtags */
		int q = 1000;
		while (*h == ';') {
			h++;
			while (*h == ' ' || *h == '\t') h++;
			if ((h[0] == 'q' || h[0] == 'Q') && h[1] == '=') {
				h += 2;
				/* qvalue = ( "0" [ "." 0*3DIGIT ] ) / ( "1" [ "." 0*3("0") ] ) */
				int v = 0, digits = 0;
				if (*h == '0' || *h == '1') {
					v = (*h - '0') * 1000;
					h++;
					if (*h == '.') {
						h++;
						int scale = 100;
						while (apr_isdigit(*h) && digits < 3) { v += (*h - '0') * scale; scale /= 10; h++; digits++; }
					}
					q = v > 1000 ? 1000 : v;
				}
				else {
					ok = 0;
				}
			}
			while (*h && *h != ',' && *h != ';') h++;
		}
		if (!ok || k == 0 || q == 0 || (tag[0] == '*' && k != 1)) continue;
		tag[k] = 0;
		int dup = 0;
		for (int i = 0; i < lp->n; i++) {
			if (lp->len[i] == k && !memcmp(lp->tag[i], tag, k)) dup = 1;
		}
		if (dup) continue;
		/* insert keeping the order: higher q first, header order among equals */
		int at = lp->n;
		while (at > 0 && qv[at - 1] < q) at--;
		for (int i = lp->n; i > at; i--) {
			memcpy(lp->tag[i], lp->tag[i - 1], sizeof lp->tag[i]);
			lp->len[i] = lp->len[i - 1];
			qv[i] = qv[i - 1];
		}
		memcpy(lp->tag[at], tag, k + 1);
		lp->len[at] = k;
		qv[at] = q;
		lp->n++;
	}
}

/* The name to answer with, and its language. */
static void choose_name(const node_view *v, const v1langs *lp, const char **name, size_t *name_len,
                        const char **lang, size_t *lang_len) {
	*name = v->mname;
	*name_len = v->mname_len;
	*lang = v->mlang;
	*lang_len = v->mlang_len;
	if (!v->mname) return;
	for (int i = 0; lp && i < lp->n; i++) {
		if (lp->tag[i][0] == '*') return;
		if (v->mlang && lp->len[i] == v->mlang_len && !memcmp(lp->tag[i], v->mlang, v->mlang_len)) return;
		if (!v->mnames) continue;
		const msgpack_object_map *m = &v->mnames->via.map;
		for (uint32_t k = 0; k < m->size; k++) {
			const msgpack_object_kv *kv = &m->ptr[k];
			if (kv->key.type == MSGPACK_OBJECT_STR && kv->val.type == MSGPACK_OBJECT_STR
			    && kv->key.via.str.size == lp->len[i] && !memcmp(kv->key.via.str.ptr, lp->tag[i], lp->len[i])) {
				*name = kv->val.via.str.ptr;
				*name_len = kv->val.via.str.size;
				*lang = kv->key.via.str.ptr;
				*lang_len = kv->key.via.str.size;
				return;
			}
		}
	}
}

/* One node object; chosen is the role index to answer with (0: the highest). */
static int put_node(const node_view *v, int pos, int chosen, int with_levels, const v1langs *lp, outbuf *b) {
	const char *t = NULL, *c = NULL;
	size_t tn = 0, cn = 0;
	if (v->nroles > 0) {
		if (chosen < 0 || (uint32_t)chosen >= v->nroles
		    || role_str(&v->roles[chosen], 0, &t, &tn) != 0 || role_str(&v->roles[chosen], 1, &c, &cn) != 0) {
			return -1;
		}
	}
	char num[32];
	out_puts(b, "{\"key\":");
	put_jsonc_string(b, v->name, v->name_len, 0);
	out_puts(b, ",\"id\":");
	put_str_or_null(b, v->mid, v->mid_len);
	const char *nm, *lg;
	size_t nml, lgl;
	choose_name(v, lp, &nm, &nml, &lg, &lgl);
	out_puts(b, ",\"name\":");
	put_str_or_null(b, nm, nml);
	out_puts(b, ",\"name_language\":");
	put_str_or_null(b, lg, lgl);
	/* every name of the place: its own first, then the others by language */
	out_puts(b, ",\"names\":{");
	if (v->mname && v->mlang) {
		put_jsonc_string(b, v->mlang, v->mlang_len, 0);
		out_puts(b, ":");
		put_jsonc_string(b, v->mname, v->mname_len, 0);
		if (v->mnames) {
			const msgpack_object_map *m = &v->mnames->via.map;
			for (uint32_t k = 0; k < m->size; k++) {
				const msgpack_object_kv *kv = &m->ptr[k];
				if (kv->key.type != MSGPACK_OBJECT_STR || kv->val.type != MSGPACK_OBJECT_STR) return -1;
				out_puts(b, ",");
				put_jsonc_string(b, kv->key.via.str.ptr, kv->key.via.str.size, 0);
				out_puts(b, ":");
				put_jsonc_string(b, kv->val.via.str.ptr, kv->val.via.str.size, 0);
			}
		}
	}
	out_puts(b, "}");
	apr_snprintf(num, sizeof num, ",\"position\":%d", pos);
	out_puts(b, num);
	out_puts(b, ",\"type\":");
	put_str_or_null(b, t, tn);
	out_puts(b, ",\"code\":");
	put_str_or_null(b, c, cn);
	out_puts(b, ",\"other_roles\":[");
	int first = 1;
	for (uint32_t i = 0; i < v->nroles; i++) {
		if ((int)i == chosen) continue;
		if (role_str(&v->roles[i], 0, &t, &tn) != 0 || role_str(&v->roles[i], 1, &c, &cn) != 0) {
			return -1;
		}
		if (!first) out_puts(b, ",");
		first = 0;
		out_puts(b, "{\"type\":");
		put_jsonc_string(b, t, tn, 0);
		out_puts(b, ",\"code\":");
		put_jsonc_string(b, c, cn, 0);
		out_puts(b, "}");
	}
	out_puts(b, "],\"postal_codes\":[");
	for (size_t i = 0; v->postal && i < v->postal_len;) {
		const char *c = memchr(v->postal + i, ',', v->postal_len - i);
		size_t n = c ? (size_t)(c - (v->postal + i)) : v->postal_len - i;
		if (i) out_puts(b, ",");
		put_jsonc_string(b, v->postal + i, n, 0);
		i += n + 1;
	}
	apr_snprintf(num, sizeof num, "],\"children_count\":%u", v->nchildren);
	out_puts(b, num);
	if (with_levels) {
		out_puts(b, ",\"levels\":{");
		for (uint32_t p = 0; p < v->nlevels; p++) {
			const msgpack_object *l = &v->levels[p];
			if (l->type != MSGPACK_OBJECT_ARRAY) return -1;
			apr_snprintf(num, sizeof num, "%s\"%u\":[", p ? "," : "", p + 1);
			out_puts(b, num);
			for (uint32_t k = 0; k < l->via.array.size; k++) {
				const msgpack_object *s = &l->via.array.ptr[k];
				if (s->type != MSGPACK_OBJECT_STR) return -1;
				if (k) out_puts(b, ",");
				put_jsonc_string(b, s->via.str.ptr, s->via.str.size, 0);
			}
			out_puts(b, "]");
		}
		out_puts(b, "}");
	}
	out_puts(b, "}");
	return 0;
}

static int v1_handler(request_rec *request) {
	if (!request->handler || strcmp(request->handler, "v1")) {
		return DECLINED;
	}
	/* every /v1 answer carries the CORS header, error answers too */
	apr_table_setn(request->headers_out, "Access-Control-Allow-Origin", "*");
	/* the names depend on Accept-Language: caches must keep one answer per header */
	apr_table_setn(request->headers_out, "Vary", "Accept-Language");
	v1langs langs;
	parse_accept_language(request, &langs);
	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "v1 is processing a request");
	const char *request_path = strip_prefix(request, "/v1");
	if (!request_path) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	if (strstr(request_path, "..") != NULL) {
		ap_log_rerror(APLOG_MARK, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}
	int children = 0, postal = 0;
	if (strncmp(request_path, "/children", 9) == 0 && (request_path[9] == '/' || request_path[9] == '\0')) {
		children = 1;
		request_path += 9;
	}
	else if (strncmp(request_path, "/postal", 7) == 0 && (request_path[7] == '/' || request_path[7] == '\0')) {
		postal = 1;
		request_path += 7;
	}
	v1query q;
	parse_v1_query(request, &q);
	if (children && q.bad) {
		return json_error(request, HTTP_BAD_REQUEST);
	}
	if (q.meta_bad) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	const dataset *ds = dataset_of(request);
	if (!ds) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	/* /<two capital letters>, then the end or a slash */
	if (request_path[0] != '/'
	    || request_path[1] < 'A' || request_path[1] > 'Z'
	    || request_path[2] < 'A' || request_path[2] > 'Z'
	    || (request_path[3] != '\0' && request_path[3] != '/')) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	uint32_t at[MAX_DEPTH + 1];   /* at[p]: node index of position p */
	int npos = 0;
	for (uint32_t i = 0; i < ds->ncountries; i++) {
		if (memcmp(ds->countries[i].code, request_path + 1, 2) == 0) {
			at[++npos] = ds->countries[i].idx;
			break;
		}
	}
	if (npos == 0) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	decoder d;
	decoder_init(&d, ds);
	if (postal) {
		/* /v1/postal/<CC>/<code>: the places the code covers */
		const char *code = request_path + 3;
		if (*code != '/') {
			decoder_destroy(&d);
			return json_error(request, HTTP_NOT_FOUND);
		}
		code++;
		size_t code_len = strlen(code);
		node_view country_node;
		const msgpack_object *paths = NULL;
		if (code_len && !strchr(code, '/')) {
			paths = postal_lookup(&d, at[1], code, code_len, &country_node);
		}
		if (!paths) {
			decoder_destroy(&d);
			return json_error(request, HTTP_NOT_FOUND);
		}
		outbuf b = {request->pool, NULL, 0, 0};
		char num[64];
		out_puts(&b, "{\"country\":\"");
		out_put(&b, request_path + 1, 2);
		out_puts(&b, "\",\"postal_code\":");
		put_jsonc_string(&b, code, code_len, 0);
		apr_snprintf(num, sizeof num, ",\"places_count\":%u,\"places\":[", paths->via.array.size);
		out_puts(&b, num);
		int rc_p = OK;
		for (uint32_t i = 0; i < paths->via.array.size && rc_p == OK; i++) {
			const msgpack_object *o = &paths->via.array.ptr[i];
			if (o->type != MSGPACK_OBJECT_STR) {
				rc_p = HTTP_INTERNAL_SERVER_ERROR;
				break;
			}
			char path_buf[1024];
			if (o->via.str.size >= sizeof path_buf) {
				rc_p = HTTP_INTERNAL_SERVER_ERROR;
				break;
			}
			memcpy(path_buf, o->via.str.ptr, o->via.str.size);
			path_buf[o->via.str.size] = 0;
			int depth = 1;
			for (const char *p = path_buf; *p; p++) {
				if (*p == '/') depth++;
			}
			uint32_t idx;
			node_view place;
			if (find_node_from(&d, path_buf, at[1], &idx) != 0 || decode_node(&d, 3, idx, &place) != 0) {
				rc_p = HTTP_INTERNAL_SERVER_ERROR;
				break;
			}
			if (i) out_puts(&b, ",");
			out_puts(&b, "{\"path\":");
			put_jsonc_string(&b, path_buf, o->via.str.size, 0);
			out_puts(&b, ",\"place\":");
			if (put_node(&place, depth, 0, 0, &langs, &b) != 0) rc_p = HTTP_INTERNAL_SERVER_ERROR;
			out_puts(&b, "}");
		}
		out_puts(&b, "]}");
		decoder_destroy(&d);
		if (rc_p != OK) {
			return json_error(request, rc_p);
		}
		return send_body(request, &b);
	}
	/* walk the path, keeping the node of every position */
	const char *s = request_path + 3;
	while (*s) {
		while (*s == '/') s++;
		if (!*s) break;
		const char *slash = strchr(s, '/');
		size_t len = slash ? (size_t)(slash - s) : strlen(s);
		if (!(len == 1 && s[0] == '.')) {
			node_view parent;
			uint32_t idx;
			if (npos >= MAX_DEPTH || decode_node(&d, 0, at[npos], &parent) != 0
			    || find_child(&d, &parent, s, len, &idx) != 0) {
				decoder_destroy(&d);
				return json_error(request, HTTP_NOT_FOUND);
			}
			at[++npos] = idx;
		}
		s += len;
	}
	/* meta checks; on the node answer a meta on the last piece picks the role */
	int chosen = 0, chosen_set = 0;
	for (int m = 0; m < q.nmeta; m++) {
		node_view v;
		int r;
		if (q.meta[m].pos > npos || decode_node(&d, 2, at[q.meta[m].pos], &v) != 0
		    || (r = find_role(&v, q.meta[m].type, q.meta[m].type_len)) < 0) {
			decoder_destroy(&d);
			return json_error(request, HTTP_NOT_FOUND);
		}
		if (q.meta[m].pos == npos && !chosen_set) {
			chosen = r;
			chosen_set = 1;
		}
	}
	node_view node;
	if (decode_node(&d, 0, at[npos], &node) != 0) {
		decoder_destroy(&d);
		return json_error(request, HTTP_NOT_FOUND);
	}
	outbuf b = {request->pool, NULL, 0, 0};
	int rc = OK;
	if (!children) {
		if (put_node(&node, npos, chosen, npos == 1, &langs, &b) != 0) rc = HTTP_INTERNAL_SERVER_ERROR;
	}
	else {
		/* the children have contiguous indices sorted by directory name */
		uint32_t count = node.nchildren, first = count ? child_index(&node, 0) : 0;
		for (uint32_t i = 1; i < count; i++) {
			uint32_t c = child_index(&node, i);
			if (c < first) first = c;
		}
		char num[96];
		apr_snprintf(num, sizeof num, "{\"limit\":%" APR_UINT64_T_FMT ",\"offset\":%" APR_UINT64_T_FMT
			",\"children_count\":%u,\"children\":[", q.limit, q.offset, count);
		out_puts(&b, num);
		uint64_t end = q.offset + q.limit;
		if (end > count) end = count;
		for (uint64_t i = q.offset; i < end && rc == OK; i++) {
			node_view child;
			if (i > q.offset) out_puts(&b, ",");
			if (decode_node(&d, 3, first + (uint32_t)i, &child) != 0 || put_node(&child, npos + 1, 0, 0, &langs, &b) != 0) {
				rc = HTTP_INTERNAL_SERVER_ERROR;
			}
		}
		out_puts(&b, "]}");
	}
	decoder_destroy(&d);
	if (rc != OK) {
		return json_error(request, rc);
	}
	return send_body(request, &b);
}

static void positions_hooks(apr_pool_t *pool) {
	ap_hook_post_config(positions_post_config, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(positions_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(tree_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(italiancaps_handler, NULL, NULL, APR_HOOK_MIDDLE);
	ap_hook_handler(v1_handler, NULL, NULL, APR_HOOK_MIDDLE);
}

module AP_MODULE_DECLARE_DATA positions_module = {
	STANDARD20_MODULE_STUFF,
	NULL,
	NULL,
	create_server_cfg,
	merge_server_cfg,
	positions_cmds,
	positions_hooks
};
