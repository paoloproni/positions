/* Builds the precompiled index file for the mmap variant.
 *
 *   build_index <data_root> <postal_root> <output_file>
 *
 * Reads the directory tree exactly as the serving modules do (readdir order,
 * only directories, "." and ".." skipped) and writes one file with the
 * complete response bodies:
 *  - /positions bodies with the same escaping as brigade_put_json_string in
 *    mod_positions.c;
 *  - /tree bodies produced by the same json-c call as mod_positions.c
 *    (JSON_C_TO_STRING_PRETTY), so the bytes match by construction;
 *  - /italiancaps bodies produced by the same json-c call
 *    (JSON_C_TO_STRING_PLAIN | JSON_C_TO_STRING_NOSLASHESCAPE).
 *
 * The output is written to <output_file>.tmp and renamed, so a running server
 * never sees a half-written file.
 *
 * Postal codes: a code given as a link is one place ({"path":"..."}, as
 * before); when the postal root holds directories of links (the v2 and v3
 * data sets), every code answers {"paths":[...]} sorted by byte order, built
 * with the same json-c call, like the msgpack variant.
 *
 * v3 data sets (the parent directory of <data_root> holds "v3-languages"):
 * the output is index version 2 (see index_format.h). Every place has names in
 * it, de, fr and coordinates (rules in v3_places.h); every node gets one
 * /positions body and one /tree body per language, and every object of a /tree
 * body starts with "lat" and "lon" (4 decimals) before the children. Without
 * the marker the output is version 1, byte for byte as before.
 */
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <json-c/json.h>
#include "index_format.h"
#include "v3_places.h"

static int format3 = 0;          /* v3-languages marker present */
static size_t root_len;          /* strlen(data_root), for relative paths */
static char real_root[PATH_MAX]; /* resolved data root: v3 reuses v2 through links */

typedef struct bnode {
	char *name;
	struct bnode **kids;     /* readdir order */
	int nkids;
	json_object *jobj;       /* subtree, children inserted in readdir order */
	char *pos_body;
	size_t pos_len;
	uint64_t index;          /* position in the final node array */
	/* v3 only: one subtree and one /positions body per language */
	char *rel;
	json_object *jobj3[V3_NLANGS];
	char *pos3[V3_NLANGS];
	size_t pos3_len[V3_NLANGS];
} bnode;

static void die(const char *msg, const char *arg) {
	fprintf(stderr, "build_index: %s %s: %s\n", msg, arg ? arg : "", strerror(errno));
	exit(1);
}

static void *xmalloc(size_t n) {
	void *p = malloc(n);
	if (!p) die("out of memory", NULL);
	return p;
}

/* ---- /positions body, same escaping as brigade_put_json_string ---- */
typedef struct { char *buf; size_t len, cap; } sbuf;

static void sbuf_put(sbuf *b, const char *data, size_t n) {
	if (b->len + n > b->cap) {
		b->cap = (b->cap + n) * 2 + 64;
		b->buf = realloc(b->buf, b->cap);
		if (!b->buf) die("out of memory", NULL);
	}
	memcpy(b->buf + b->len, data, n);
	b->len += n;
}

static void sbuf_puts(sbuf *b, const char *s) { sbuf_put(b, s, strlen(s)); }

static void put_json_string(sbuf *b, const char *s) {
	sbuf_puts(b, "\"");
	for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
		if (*p == '"' || *p == '\\' || *p < 0x20) {
			char esc[8];
			switch (*p) {
				case '"':  strcpy(esc, "\\\""); break;
				case '\\': strcpy(esc, "\\\\"); break;
				case '\b': strcpy(esc, "\\b"); break;
				case '\f': strcpy(esc, "\\f"); break;
				case '\n': strcpy(esc, "\\n"); break;
				case '\r': strcpy(esc, "\\r"); break;
				case '\t': strcpy(esc, "\\t"); break;
				default:   snprintf(esc, sizeof esc, "\\u%04x", *p); break;
			}
			sbuf_puts(b, esc);
		}
		else {
			sbuf_put(b, (const char *)p, 1);
		}
	}
	sbuf_puts(b, "\"");
}

/* ---- scanning ---- */
static int is_dir(const char *path, const struct dirent *e) {
	if (e->d_type == DT_DIR) return 1;
	if (e->d_type != DT_UNKNOWN) return 0;
	struct stat st;
	char p[PATH_MAX];
	snprintf(p, sizeof p, "%s/%s", path, e->d_name);
	return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static uint64_t total_nodes = 1;

static bnode *scan3(const char *path, const char *name);

static bnode *scan(const char *path, const char *name) {
	if (format3) {
		return scan3(path, name);
	}
	bnode *node = xmalloc(sizeof *node);
	memset(node, 0, sizeof *node);
	node->name = strdup(name);
	node->jobj = json_object_new_object();

	DIR *d = opendir(path);
	if (!d) die("cannot open", path);
	int cap = 16;
	node->kids = xmalloc(cap * sizeof(bnode *));
	struct dirent *e;
	while ((e = readdir(d)) != NULL) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (!is_dir(path, e)) continue;
		char child_path[PATH_MAX];
		snprintf(child_path, sizeof child_path, "%s/%s", path, e->d_name);
		if (node->nkids == cap) {
			cap *= 2;
			node->kids = realloc(node->kids, cap * sizeof(bnode *));
			if (!node->kids) die("out of memory", NULL);
		}
		bnode *child = scan(child_path, e->d_name);
		node->kids[node->nkids++] = child;
		json_object_object_add(node->jobj, child->name, json_object_get(child->jobj));
		total_nodes++;
	}
	closedir(d);

	sbuf b = {0};
	sbuf_puts(&b, "[");
	for (int i = 0; i < node->nkids; i++) {
		if (i > 0) sbuf_puts(&b, ", ");
		put_json_string(&b, node->kids[i]->name);
	}
	sbuf_puts(&b, "]");
	node->pos_body = b.buf;
	node->pos_len = b.len;
	return node;
}

/* v3: the same walk, with one subtree per language; every object starts with
 * the place's coordinates, then the children under their localized names. */
static bnode *scan3(const char *path, const char *name) {
	bnode *node = xmalloc(sizeof *node);
	memset(node, 0, sizeof *node);
	node->name = strdup(name);
	node->rel = strdup(path + root_len);
	char lat[32], lon[32];
	int64_t lat_e4 = v3_lat_e4(node->rel), lon_e4 = v3_lon_e4(node->rel);
	v3_coord_text(lat, sizeof lat, lat_e4);
	v3_coord_text(lon, sizeof lon, lon_e4);
	for (int l = 0; l < V3_NLANGS; l++) {
		node->jobj3[l] = json_object_new_object();
		json_object_object_add(node->jobj3[l], "lat", json_object_new_double_s(lat_e4 / 10000.0, lat));
		json_object_object_add(node->jobj3[l], "lon", json_object_new_double_s(lon_e4 / 10000.0, lon));
	}

	DIR *d = opendir(path);
	if (!d) die("cannot open", path);
	int cap = 16;
	node->kids = xmalloc(cap * sizeof(bnode *));
	struct dirent *e;
	while ((e = readdir(d)) != NULL) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (!is_dir(path, e)) continue;
		char child_path[PATH_MAX];
		snprintf(child_path, sizeof child_path, "%s/%s", path, e->d_name);
		if (node->nkids == cap) {
			cap *= 2;
			node->kids = realloc(node->kids, cap * sizeof(bnode *));
			if (!node->kids) die("out of memory", NULL);
		}
		bnode *child = scan3(child_path, e->d_name);
		node->kids[node->nkids++] = child;
		char loc[PATH_MAX];
		for (int l = 0; l < V3_NLANGS; l++) {
			v3_localize(loc, child->name, l);
			json_object_object_add(node->jobj3[l], loc, json_object_get(child->jobj3[l]));
		}
		total_nodes++;
	}
	closedir(d);

	for (int l = 0; l < V3_NLANGS; l++) {
		sbuf b = {0};
		char loc[PATH_MAX];
		sbuf_puts(&b, "[");
		for (int i = 0; i < node->nkids; i++) {
			if (i > 0) sbuf_puts(&b, ", ");
			v3_localize(loc, node->kids[i]->name, l);
			put_json_string(&b, loc);
		}
		sbuf_puts(&b, "]");
		node->pos3[l] = b.buf;
		node->pos3_len[l] = b.len;
	}
	return node;
}

static int cmp_kid(const void *a, const void *b) {
	return strcmp((*(bnode *const *)a)->name, (*(bnode *const *)b)->name);
}

/* ---- postal codes ---- */
typedef struct { uint32_t code; char *body; size_t len; } bcap;

static int cmp_cap(const void *a, const void *b) {
	uint32_t x = ((const bcap *)a)->code, y = ((const bcap *)b)->code;
	return x < y ? -1 : x > y;
}

static int cmp_str(const void *a, const void *b) {
	return strcmp(*(char *const *)a, *(char *const *)b);
}

/* Reads one link; returns the target with the data root removed, or NULL.
 * The target may carry the data root as given or its resolved path. */
static char *read_place(const char *link, const char *data_root, size_t tree_len) {
	char target[PATH_MAX];
	ssize_t len = readlink(link, target, sizeof target - 1);
	if (len <= 0) return NULL;
	target[len] = '\0';
	if ((size_t)len > tree_len && strncmp(target, data_root, tree_len) == 0) {
		return strdup(target + tree_len);
	}
	size_t real_len = strlen(real_root);
	if (real_len && (size_t)len > real_len && strncmp(target, real_root, real_len) == 0) {
		return strdup(target + real_len);
	}
	return NULL;
}

static bcap *load_caps(const char *postal_root, const char *data_root, size_t *count) {
	DIR *d = opendir(postal_root);
	if (!d) die("cannot open", postal_root);
	size_t cap = 1024, n = 0;
	bcap *caps = xmalloc(cap * sizeof(bcap));
	char ***places = xmalloc(cap * sizeof(char **));
	int *nplaces = xmalloc(cap * sizeof(int));
	int lists = 0;   /* a code is a directory: every code answers a list */
	const size_t tree_len = strlen(data_root);
	struct dirent *e;
	while ((e = readdir(d)) != NULL) {
		if (strlen(e->d_name) != 5 || strspn(e->d_name, "0123456789") != 5) continue;
		char link[PATH_MAX];
		snprintf(link, sizeof link, "%s//%s", postal_root, e->d_name);
		struct stat st;
		if (lstat(link, &st) != 0) continue;
		char **paths = NULL;
		int np = 0;
		if (S_ISDIR(st.st_mode)) {
			lists = 1;
			DIR *pd = opendir(link);
			if (!pd) die("cannot open", link);
			int pcap = 4;
			paths = xmalloc(pcap * sizeof(char *));
			struct dirent *pe;
			while ((pe = readdir(pd)) != NULL) {
				if (!strcmp(pe->d_name, ".") || !strcmp(pe->d_name, "..")) continue;
				char plink[PATH_MAX];
				snprintf(plink, sizeof plink, "%s/%s", link, pe->d_name);
				char *place = read_place(plink, data_root, tree_len);
				if (!place) continue;
				if (np == pcap) {
					pcap *= 2;
					paths = realloc(paths, pcap * sizeof(char *));
					if (!paths) die("out of memory", NULL);
				}
				paths[np++] = place;
			}
			closedir(pd);
			qsort(paths, np, sizeof(char *), cmp_str);
		}
		else {
			char *place = read_place(link, data_root, tree_len);
			if (place) {
				paths = xmalloc(sizeof(char *));
				paths[np++] = place;
			}
		}
		if (np == 0) continue;
		if (n == cap) {
			cap *= 2;
			caps = realloc(caps, cap * sizeof(bcap));
			places = realloc(places, cap * sizeof(char **));
			nplaces = realloc(nplaces, cap * sizeof(int));
			if (!caps || !places || !nplaces) die("out of memory", NULL);
		}
		caps[n].code = (uint32_t)atoi(e->d_name);
		places[n] = paths;
		nplaces[n] = np;
		n++;
	}
	closedir(d);
	for (size_t i = 0; i < n; i++) {
		json_object *o = json_object_new_object();
		if (lists) {
			json_object *a = json_object_new_array();
			for (int k = 0; k < nplaces[i]; k++) json_object_array_add(a, json_object_new_string(places[i][k]));
			json_object_object_add(o, "paths", a);
		}
		else {
			json_object_object_add(o, "path", json_object_new_string(places[i][0]));
		}
		const char *s = json_object_to_json_string_ext(o, JSON_C_TO_STRING_PLAIN | JSON_C_TO_STRING_NOSLASHESCAPE);
		caps[i].body = strdup(s);
		caps[i].len = strlen(s);
		json_object_put(o);
	}
	qsort(caps, n, sizeof(bcap), cmp_cap);
	*count = n;
	return caps;
}

/* ---- writing ---- */
static uint64_t blob_pos;

static uint64_t emit(FILE *f, const char *data, size_t len) {
	uint64_t off = blob_pos;
	if (fwrite(data, 1, len, f) != len) die("write failed", NULL);
	blob_pos += len;
	return off;
}

int main(int argc, char **argv) {
	if (argc != 4) {
		fprintf(stderr, "usage: build_index <data_root> <postal_root> <output_file>\n");
		return 1;
	}
	const char *data_root = argv[1], *postal_root = argv[2], *out = argv[3];
	{
		char marker[PATH_MAX], parent[PATH_MAX];
		snprintf(parent, sizeof parent, "%s", data_root);
		char *slash = strrchr(parent, '/');
		if (slash) *slash = 0;
		snprintf(marker, sizeof marker, "%s/v3-languages", parent);
		format3 = access(marker, F_OK) == 0;
	}
	if (!realpath(data_root, real_root)) real_root[0] = 0;
	root_len = strlen(data_root);

	bnode *root = scan(data_root, "");
	size_t ncaps;
	bcap *caps = load_caps(postal_root, data_root, &ncaps);

	/* Assign indices so that every node's children are contiguous and sorted. */
	bnode **order = xmalloc(total_nodes * sizeof(bnode *));
	uint64_t head = 0, tail = 0;
	order[tail++] = root;
	root->index = 0;
	while (head < tail) {
		bnode *n = order[head++];
		qsort(n->kids, n->nkids, sizeof(bnode *), cmp_kid);
		for (int i = 0; i < n->nkids; i++) {
			n->kids[i]->index = tail;
			order[tail++] = n->kids[i];
		}
	}

	char tmp[PATH_MAX];
	snprintf(tmp, sizeof tmp, "%s.tmp", out);
	FILE *f = fopen(tmp, "w");
	if (!f) die("cannot create", tmp);

	if (format3) {
		idx_header2 hdr2;
		memset(&hdr2, 0, sizeof hdr2);
		memcpy(hdr2.magic, IDX_MAGIC_2, 8);
		hdr2.nnodes = total_nodes;
		hdr2.nodes_off = sizeof hdr2;
		hdr2.ncaps = ncaps;
		hdr2.caps_off = hdr2.nodes_off + total_nodes * sizeof(idx_node2);
		hdr2.nlangs = V3_NLANGS;
		for (int l = 0; l < V3_NLANGS; l++) snprintf(hdr2.langs[l], sizeof hdr2.langs[l], "%s", V3_LANGS[l]);
		blob_pos = hdr2.caps_off + ncaps * sizeof(idx_cap);
		idx_node2 *nodes2 = xmalloc(total_nodes * sizeof(idx_node2));
		idx_cap *icaps2 = xmalloc((ncaps ? ncaps : 1) * sizeof(idx_cap));
		if (fseeko(f, (off_t)blob_pos, SEEK_SET) != 0) die("seek failed", tmp);
		for (uint64_t i = 0; i < total_nodes; i++) {
			bnode *n = order[i];
			idx_node2 *in = &nodes2[i];
			memset(in, 0, sizeof *in);
			in->name_len = (uint32_t)strlen(n->name);
			in->name_off = emit(f, n->name, in->name_len);
			for (int l = 0; l < V3_NLANGS; l++) {
				in->pos_len[l] = (uint32_t)n->pos3_len[l];
				in->pos_off[l] = emit(f, n->pos3[l], n->pos3_len[l]);
				const char *tree = json_object_to_json_string_ext(n->jobj3[l], JSON_C_TO_STRING_PRETTY);
				in->tree_len[l] = (uint32_t)strlen(tree);
				in->tree_off[l] = emit(f, tree, in->tree_len[l]);
			}
			in->first_child = n->nkids ? n->kids[0]->index : 0;
			in->nchildren = (uint32_t)n->nkids;
			in->lang_mask = (1u << V3_NLANGS) - 1;   /* every place has the three names */
			in->primary = 0;                         /* first language: "it" */
		}
		for (size_t i = 0; i < ncaps; i++) {
			icaps2[i].code = caps[i].code;
			icaps2[i].body_len = (uint32_t)caps[i].len;
			icaps2[i].body_off = emit(f, caps[i].body, caps[i].len);
		}
		hdr2.file_size = blob_pos;
		if (fseeko(f, 0, SEEK_SET) != 0) die("seek failed", tmp);
		if (fwrite(&hdr2, sizeof hdr2, 1, f) != 1) die("write failed", tmp);
		if (fwrite(nodes2, sizeof(idx_node2), total_nodes, f) != total_nodes) die("write failed", tmp);
		if (ncaps && fwrite(icaps2, sizeof(idx_cap), ncaps, f) != ncaps) die("write failed", tmp);
		if (fclose(f) != 0) die("close failed", tmp);
		if (rename(tmp, out) != 0) die("rename failed", out);
		fprintf(stderr, "build_index: version 2 (%d languages), %llu nodes, %zu codes, %llu bytes -> %s\n",
			V3_NLANGS, (unsigned long long)total_nodes, ncaps, (unsigned long long)blob_pos, out);
		return 0;
	}

	idx_header hdr;
	memset(&hdr, 0, sizeof hdr);
	memcpy(hdr.magic, IDX_MAGIC, 8);
	hdr.nnodes = total_nodes;
	hdr.nodes_off = sizeof hdr;
	hdr.ncaps = ncaps;
	hdr.caps_off = hdr.nodes_off + total_nodes * sizeof(idx_node);
	blob_pos = hdr.caps_off + ncaps * sizeof(idx_cap);

	/* Blob first (bodies and names), collecting offsets in memory. */
	idx_node *nodes = xmalloc(total_nodes * sizeof(idx_node));
	idx_cap *icaps = xmalloc((ncaps ? ncaps : 1) * sizeof(idx_cap));
	if (fseek(f, (long)blob_pos, SEEK_SET) != 0) die("seek failed", tmp);
	for (uint64_t i = 0; i < total_nodes; i++) {
		bnode *n = order[i];
		idx_node *in = &nodes[i];
		in->name_len = (uint32_t)strlen(n->name);
		in->name_off = emit(f, n->name, in->name_len);
		in->pos_len = (uint32_t)n->pos_len;
		in->pos_off = emit(f, n->pos_body, n->pos_len);
		const char *tree = json_object_to_json_string_ext(n->jobj, JSON_C_TO_STRING_PRETTY);
		in->tree_len = (uint32_t)strlen(tree);
		in->tree_off = emit(f, tree, in->tree_len);
		in->first_child = n->nkids ? n->kids[0]->index : 0;
		in->nchildren = (uint32_t)n->nkids;
	}
	for (size_t i = 0; i < ncaps; i++) {
		icaps[i].code = caps[i].code;
		icaps[i].body_len = (uint32_t)caps[i].len;
		icaps[i].body_off = emit(f, caps[i].body, caps[i].len);
	}
	hdr.file_size = blob_pos;

	if (fseek(f, 0, SEEK_SET) != 0) die("seek failed", tmp);
	if (fwrite(&hdr, sizeof hdr, 1, f) != 1) die("write failed", tmp);
	if (fwrite(nodes, sizeof(idx_node), total_nodes, f) != total_nodes) die("write failed", tmp);
	if (ncaps && fwrite(icaps, sizeof(idx_cap), ncaps, f) != ncaps) die("write failed", tmp);
	if (fclose(f) != 0) die("close failed", tmp);
	if (rename(tmp, out) != 0) die("rename failed", out);

	fprintf(stderr, "build_index: %llu nodes, %zu codes, %llu bytes -> %s\n",
		(unsigned long long)total_nodes, ncaps, (unsigned long long)blob_pos, out);
	return 0;
}
