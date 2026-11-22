/* Builds the MessagePack data file for the msgpack variant.
 *
 *   build_msgpack <data_root> <postal_root> <output_file>
 *
 * The output is ONE standard MessagePack document (any MessagePack decoder can
 * read it): a map with five entries, always in this order:
 *
 *   "format": "positions-msgpack/1"
 *   "countries": map {ISO 3166-1 alpha-2 code: node index of the country},
 *             sorted by code. The codes come from the "country-code" metadata
 *             file of each direct child of <data_root> (see load_countries).
 *   "index":  bin, little-endian uint32 values:
 *               nnodes, ncaps,
 *               nnodes x (byte offset of node i in the file),
 *               ncaps  x (code, byte offset of its path string in the file)
 *             The caps entries are sorted by code. This table lets the server
 *             decode one node without decoding the whole document.
 *   "nodes":  array of nnodes maps {"n": name, "c": [child indices]}.
 *             Node 0 is the root (name ""). "c" lists the children in readdir
 *             order (the order of the JSON output). The children of a node
 *             have contiguous indices sorted by name, so min(c) .. min(c)+len(c)-1
 *             can be searched by binary search.
 *   "caps":   map {5-digit code: path with the data root removed}, in code order.
 *
 * Format 2 ("positions-msgpack/2") is written when at least one entry of
 * <postal_root> is a directory: then a postal code can belong to several
 * places, <postal_root>/<code>/ holds one link per place, and every value of
 * "caps" is an array of paths sorted by byte order (an array of one for a
 * code given as a single link). Everything else is the same as format 1.
 * With only links in <postal_root> the output is format 1, byte for byte the
 * same as before format 2 existed.
 *
 * Format 3 ("positions-msgpack/3") is written when the parent directory of
 * <data_root> holds a file named "v3-languages": every place then has names in
 * three languages and coordinates, all computed deterministically from the
 * place so that no extra source file is needed and any tool can recompute them:
 *   - "it" (the primary language): the directory name itself;
 *   - "de", "fr": fixed vowel permutations of the directory name (a bijection,
 *     so the names stay unique among siblings);
 *   - lat, lon: from a 64-bit FNV-1a hash of the place's path, as integers in
 *     1/10000 degree: lat in -90.0000..+90.0000, lon in -180.0000..+180.0000.
 * A format-3 node is {"n": name, "c": [children], "p": "it",
 * "t": {"de": name, "fr": name}, "a": lat_e4, "o": lon_e4,
 * "s": [first-language names of the children, sorted]}; the caps are the
 * arrays of format 2. "s" lets the server find a child and list the children
 * in their first language without decoding every child node (s[i] is the name
 * of child node min(c) + i). Everything else is the same.
 *
 * Types, roles and codes (all formats): a node directory may hold a file named
 * "metadata", one "key: value" per line. "name" is the official name,
 * "type" the node's type, then one "role:" line followed by its "code:" line
 * per role, highest level (nearest to the country) first; "type" must be the
 * first role. Other keys are ignored. A node with a metadata file gains:
 *   "m": official name (string, only when the file has "name"),
 *   "g": the language of "m" (string, from the "language:" line), for
 *        example "it" or "de"; only with "m",
 *   "w": {language: name} the other names of the place, from the
 *        "name-<language>:" lines, sorted by language; only when there are
 *        such lines, and only with "m" and "g",
 *   "i": identifier (string, only when the file has "id"); it must be unique
 *        within its country, the build stops otherwise,
 *   "r": [[type, code], ...] its roles in file order; every code a string.
 *   "z": the postal codes of the place, from the "postal:" lines, sorted,
 *        without repetitions, joined with "," into one string (one string
 *        decodes faster than an array: /tree walks every node). A postal
 *        code may not contain ",".
 * A country node also gains
 *   "q": bin, the reverse of "z" for its subtree, so that decoding the
 *        country node does not parse it: little-endian uint32 count, then
 *        count x uint32 offset (from the start of the bin) of an entry, then
 *        the entries, each a MessagePack array [code, [paths]], sorted by
 *        code (byte order) for a binary search. The paths start at the
 *        country (for example "/tirol/innsbruck-stadt/innsbruck"), sorted. /cap and the "caps" entry are not touched: they keep the
 *        old one-place-per-code model of /italiancaps.
 * A country node (one with a country-code file) also gains
 *   "l": [[types at position 1], [types at position 2], ...], one sorted list
 *        of the distinct role types of all nodes at that position of the
 *        country's subtree (position 1 is the country); an empty list when no
 *        node at that position has a type.
 * A node without a metadata file has none of these keys.
 *
 * The tree is read exactly as the serving modules read it (readdir order, only
 * directories, "." and ".." skipped); postal codes as mod_positions.c reads
 * them (readlink, target must start with the data root). After writing, the
 * file is decoded completely with msgpack_unpack_next as a self-check. The
 * output is written to <output_file>.tmp and renamed.
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <msgpack.h>

#define FORMAT_NAME_1 "positions-msgpack/1"
#define FORMAT_NAME_2 "positions-msgpack/2"
#define FORMAT_NAME_3 "positions-msgpack/3"

static int format2 = 0;   /* set when a postal code is a directory of links */
static int format3 = 0;   /* set when <data_root>/../v3-languages exists */

/* ---- deterministic names and coordinates (format 3) ---- */
/* Vowel permutations, one per language; accented vowels follow the plain ones
 * (2-byte UTF-8: 0xC3 then the low byte). check_localized.py repeats this. */
typedef struct { char plain[6], mapped[6]; unsigned char acc[6], accmap[6]; } langmap;
static const langmap LANG_DE = { "aeiou", "uieao", {0xA0,0xA8,0xAC,0xB2,0xB9}, {0xB9,0xAC,0xA8,0xA0,0xB2} };
static const langmap LANG_FR = { "aeiou", "eaoui", {0xA0,0xA8,0xAC,0xB2,0xB9}, {0xA8,0xA0,0xB2,0xB9,0xAC} };

static void localize(char *dst, const char *src, const langmap *m) {
	const unsigned char *p = (const unsigned char *)src;
	unsigned char *q = (unsigned char *)dst;
	while (*p) {
		if (*p == 0xC3 && p[1]) {
			q[0] = 0xC3;
			q[1] = p[1];
			for (int i = 0; i < 5; i++) if (m->acc[i] == p[1]) { q[1] = m->accmap[i]; break; }
			p += 2; q += 2;
		}
		else {
			*q = *p;
			const char *hit = strchr(m->plain, (char)*p);
			if (hit && *p) *q = (unsigned char)m->mapped[hit - m->plain];
			p++; q++;
		}
	}
	*q = 0;
}

static uint64_t fnv1a64(const char *salt, const char *s) {
	uint64_t h = 14695981039346656037ULL;
	for (const unsigned char *p = (const unsigned char *)salt; *p; p++) { h ^= *p; h *= 1099511628211ULL; }
	for (const unsigned char *p = (const unsigned char *)s; *p; p++) { h ^= *p; h *= 1099511628211ULL; }
	return h;
}

static int64_t lat_e4(const char *rel) { return (int64_t)(fnv1a64("lat:", rel) % 1800001) - 900000; }
static int64_t lon_e4(const char *rel) { return (int64_t)(fnv1a64("lon:", rel) % 3600001) - 1800000; }

typedef struct bnode {
	char *name;
	char *rel;               /* path with the data root removed, "" for the root */
	struct bnode **kids;     /* readdir order */
	struct bnode **sorted;   /* by name */
	int nkids;
	uint32_t index;
	char *mname;             /* metadata "name", or NULL */
	char *mlang;             /* metadata "language", or NULL */
	char **olang, **oname;   /* metadata "name-<language>" lines, sorted by language */
	int nother;
	char *mid;               /* metadata "id", or NULL */
	char **postal;           /* metadata "postal" lines, sorted */
	int npostal;
	char **rtype, **rcode;   /* metadata roles, highest level first */
	int nroles;
	char ***levels;          /* country nodes: per position, NULL-terminated sorted types */
	int nlevels;
	int is_country;
} bnode;

static void die(const char *msg, const char *arg) {
	fprintf(stderr, "build_msgpack: %s %s: %s\n", msg, arg ? arg : "", strerror(errno));
	exit(1);
}

static void *xmalloc(size_t n) {
	void *p = malloc(n ? n : 1);
	if (!p) die("out of memory", NULL);
	return p;
}

static int is_dir(const char *path, const struct dirent *e) {
	if (e->d_type == DT_DIR) return 1;
	if (e->d_type != DT_UNKNOWN) return 0;
	struct stat st;
	char p[PATH_MAX];
	snprintf(p, sizeof p, "%s/%s", path, e->d_name);
	return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static uint32_t total_nodes = 1;

static int cmp_kid(const void *a, const void *b) {
	return strcmp((*(bnode *const *)a)->name, (*(bnode *const *)b)->name);
}

static size_t root_len;   /* strlen(data_root), to derive the relative path */

static int nodes_without_type = 0;

static char *trim(char *p) {
	while (*p == ' ' || *p == '\t') p++;
	char *e = p + strlen(p);
	while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
	return p;
}

static void bad_meta(const char *file, const char *why) {
	fprintf(stderr, "build_msgpack: %s: %s\n", file, why);
	exit(1);
}

/* Reads <path>/metadata, see the header comment. */
static int cmp_str(const void *a, const void *b);

static int is_lang(const char *s) {
	size_t n = strlen(s);
	if (n < 2 || n > 3) return 0;
	for (size_t i = 0; i < n; i++) {
		if (s[i] < 'a' || s[i] > 'z') return 0;
	}
	return 1;
}

static void read_metadata(const char *path, bnode *node) {
	char file[PATH_MAX];
	snprintf(file, sizeof file, "%s/metadata", path);
	FILE *f = fopen(file, "r");
	if (!f) {
		nodes_without_type++;
		return;
	}
	char line[4096], *type = NULL;
	int cap = 0, open_role = 0;
	while (fgets(line, sizeof line, f)) {
		char *colon = strchr(line, ':');
		if (!colon) continue;
		*colon = 0;
		char *key = trim(line), *val = trim(colon + 1);
		if (!strcmp(key, "name")) {
			node->mname = strdup(val);
		}
		else if (!strcmp(key, "language")) {
			if (!is_lang(val)) bad_meta(file, "language is not 2 or 3 lower-case letters");
			node->mlang = strdup(val);
		}
		else if (!strncmp(key, "name-", 5)) {
			if (!is_lang(key + 5)) bad_meta(file, "name-<language>: the language is not 2 or 3 lower-case letters");
			if (!*val) bad_meta(file, "empty name");
			node->olang = realloc(node->olang, (node->nother + 1) * sizeof(char *));
			node->oname = realloc(node->oname, (node->nother + 1) * sizeof(char *));
			if (!node->olang || !node->oname) die("out of memory", NULL);
			node->olang[node->nother] = strdup(key + 5);
			node->oname[node->nother++] = strdup(val);
		}
		else if (!strcmp(key, "id")) {
			if (!*val) bad_meta(file, "empty id");
			node->mid = strdup(val);
		}
		else if (!strcmp(key, "postal")) {
			if (!*val) bad_meta(file, "empty postal code");
			if (strchr(val, ',')) bad_meta(file, "postal code with a comma");
			node->postal = realloc(node->postal, (node->npostal + 1) * sizeof(char *));
			if (!node->postal) die("out of memory", NULL);
			node->postal[node->npostal++] = strdup(val);
		}
		else if (!strcmp(key, "type")) {
			type = strdup(val);
		}
		else if (!strcmp(key, "role")) {
			if (open_role) bad_meta(file, "role without code");
	if (node->mlang && !node->mname) bad_meta(file, "language without name");
	if (node->nother && (!node->mname || !node->mlang)) bad_meta(file, "name-<language> without name and language");
	/* sort the other names by language (insertion sort, a handful at most) */
	for (int i = 1; i < node->nother; i++) {
		for (int k = i; k > 0 && strcmp(node->olang[k - 1], node->olang[k]) > 0; k--) {
			char *t = node->olang[k]; node->olang[k] = node->olang[k - 1]; node->olang[k - 1] = t;
			t = node->oname[k]; node->oname[k] = node->oname[k - 1]; node->oname[k - 1] = t;
		}
	}
	for (int i = 0; i < node->nother; i++) {
		if (!strcmp(node->olang[i], node->mlang)) bad_meta(file, "name-<language> repeats the language of name");
		if (i && !strcmp(node->olang[i - 1], node->olang[i])) bad_meta(file, "a language given twice");
	}
	qsort(node->postal, node->npostal, sizeof(char *), cmp_str);
	for (int i = 1; i < node->npostal; i++) {
		if (!strcmp(node->postal[i - 1], node->postal[i])) bad_meta(file, "postal code given twice");
	}
			if (!*val) bad_meta(file, "empty role");
			if (node->nroles == cap) {
				cap = cap ? 2 * cap : 4;
				node->rtype = realloc(node->rtype, cap * sizeof(char *));
				node->rcode = realloc(node->rcode, cap * sizeof(char *));
				if (!node->rtype || !node->rcode) die("out of memory", NULL);
			}
			node->rtype[node->nroles] = strdup(val);
			node->rcode[node->nroles++] = NULL;
			open_role = 1;
		}
		else if (!strcmp(key, "code")) {
			if (!open_role) bad_meta(file, "code without role");
			if (!*val) bad_meta(file, "empty code");
			node->rcode[node->nroles - 1] = strdup(val);
			open_role = 0;
		}
	}
	fclose(f);
	if (open_role) bad_meta(file, "role without code");
	if (!type || node->nroles == 0) bad_meta(file, "no type or no role");
	if (strcmp(type, node->rtype[0])) bad_meta(file, "type is not the first role");
	for (int i = 1; i < node->nroles; i++) {
		for (int k = 0; k < i; k++) {
			if (!strcmp(node->rtype[i], node->rtype[k])) bad_meta(file, "role given twice");
		}
	}
	free(type);
}

static bnode *scan(const char *path, const char *name) {
	bnode *node = xmalloc(sizeof *node);
	memset(node, 0, sizeof *node);
	node->name = strdup(name);
	node->rel = strdup(path + root_len);
	if (path[root_len]) read_metadata(path, node);   /* the data root itself is not a place */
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
		node->kids[node->nkids++] = scan(child_path, e->d_name);
		total_nodes++;
	}
	closedir(d);
	node->sorted = xmalloc(node->nkids * sizeof(bnode *));
	memcpy(node->sorted, node->kids, node->nkids * sizeof(bnode *));
	qsort(node->sorted, node->nkids, sizeof(bnode *), cmp_kid);
	return node;
}

typedef struct { uint32_t code; char key[6]; char **paths; int npaths; } bcap;

static int cmp_str(const void *a, const void *b) {
	return strcmp(*(char *const *)a, *(char *const *)b);
}

/* The data root as given and, when it goes through symbolic links (the v3
 * sets reuse the v2 directories), also its resolved path: a link target may
 * carry either prefix. On v1/v2 data both strings are equal. */
static char real_root[PATH_MAX];

/* Reads one link; returns the target with the data root removed, or NULL. */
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

static int cmp_cap(const void *a, const void *b) {
	uint32_t x = ((const bcap *)a)->code, y = ((const bcap *)b)->code;
	return x < y ? -1 : x > y;
}

static bcap *load_caps(const char *postal_root, const char *data_root, uint32_t *count) {
	DIR *d = opendir(postal_root);
	if (!d) die("cannot open", postal_root);
	size_t cap = 1024, n = 0;
	bcap *caps = xmalloc(cap * sizeof(bcap));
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
			format2 = 1;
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
			if (!caps) die("out of memory", NULL);
		}
		caps[n].code = (uint32_t)atoi(e->d_name);
		memcpy(caps[n].key, e->d_name, 6);
		caps[n].paths = paths;
		caps[n].npaths = np;
		n++;
	}
	closedir(d);
	qsort(caps, n, sizeof(bcap), cmp_cap);
	*count = (uint32_t)n;
	return caps;
}

/* ---- countries ----
 * Every direct child of <data_root> may carry a metadata file named
 * "country-code" holding its ISO 3166-1 alpha-2 code in capital letters
 * (whitespace around it is ignored). The codes go into the "countries" entry
 * of the output, a map {code: node index}, sorted by code. Nothing else knows
 * a country: adding one is a directory, its metadata file and a rebuild. */
typedef struct { char code[3]; uint32_t idx; } ccountry;

static int cmp_country(const void *a, const void *b) {
	return memcmp(((const ccountry *)a)->code, ((const ccountry *)b)->code, 2);
}

static ccountry *load_countries(const char *data_root, const bnode *root, uint32_t *count) {
	ccountry *list = xmalloc((root->nkids ? root->nkids : 1) * sizeof(ccountry));
	uint32_t n = 0;
	for (int i = 0; i < root->nkids; i++) {
		char path[PATH_MAX];
		snprintf(path, sizeof path, "%s/%s/country-code", data_root, root->kids[i]->name);
		FILE *f = fopen(path, "r");
		if (!f) continue;
		char buf[16];
		size_t got = fread(buf, 1, sizeof buf - 1, f);
		fclose(f);
		buf[got] = 0;
		char *p = buf;
		while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
		char *e = p;
		while (*e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\r') e++;
		*e = 0;
		if (strlen(p) != 2 || p[0] < 'A' || p[0] > 'Z' || p[1] < 'A' || p[1] > 'Z') {
			fprintf(stderr, "build_msgpack: %s: not a two-capital-letter code, ignored\n", path);
			continue;
		}
		memcpy(list[n].code, p, 3);
		list[n].idx = root->kids[i]->index;
		n++;
	}
	qsort(list, n, sizeof(ccountry), cmp_country);
	for (uint32_t i = 1; i < n; i++) {
		if (memcmp(list[i - 1].code, list[i].code, 2) == 0) {
			fprintf(stderr, "build_msgpack: country code %s given twice\n", list[i].code);
			exit(1);
		}
	}
	*count = n;
	return list;
}


/* ---- postal codes of a country: code -> the paths it covers ---- */
typedef struct { char *code; char **paths; int npaths; } cpostal;

static cpostal *cpost;
static int ncpost, cpost_cap;
static size_t country_rel_len;

static int cmp_cpostal(const void *a, const void *b) {
	return strcmp(((const cpostal *)a)->code, ((const cpostal *)b)->code);
}

static void collect_postal(const bnode *n) {
	for (int i = 0; i < n->npostal; i++) {
		cpostal *e = NULL;
		for (int k = 0; k < ncpost; k++) {
			if (!strcmp(cpost[k].code, n->postal[i])) { e = &cpost[k]; break; }
		}
		if (!e) {
			if (ncpost == cpost_cap) {
				cpost_cap = cpost_cap ? 2 * cpost_cap : 64;
				cpost = realloc(cpost, cpost_cap * sizeof(cpostal));
				if (!cpost) die("out of memory", NULL);
			}
			e = &cpost[ncpost++];
			e->code = n->postal[i];
			e->paths = NULL;
			e->npaths = 0;
		}
		e->paths = realloc(e->paths, (e->npaths + 1) * sizeof(char *));
		if (!e->paths) die("out of memory", NULL);
		e->paths[e->npaths++] = n->rel + country_rel_len;
	}
	for (int i = 0; i < n->nkids; i++) collect_postal(n->sorted[i]);
}

/* Fills cpost/ncpost with the postal codes of one country, sorted. */
static void compute_postal(const bnode *country) {
	ncpost = 0;
	country_rel_len = strlen(country->rel);
	collect_postal(country);
	qsort(cpost, ncpost, sizeof(cpostal), cmp_cpostal);
	for (int i = 0; i < ncpost; i++) qsort(cpost[i].paths, cpost[i].npaths, sizeof(char *), cmp_str);
}

/* ---- levels of a country: distinct role types per position ---- */
static void collect_levels(const bnode *n, int pos, bnode *country) {
	if (pos > country->nlevels) {
		country->levels = realloc(country->levels, pos * sizeof(char **));
		if (!country->levels) die("out of memory", NULL);
		country->levels[pos - 1] = xmalloc(sizeof(char *));
		country->levels[pos - 1][0] = NULL;
		country->nlevels = pos;
	}
	char ***lv = &country->levels[pos - 1];
	for (int r = 0; r < n->nroles; r++) {
		int k = 0, found = 0;
		for (; (*lv)[k]; k++) {
			if (!strcmp((*lv)[k], n->rtype[r])) found = 1;
		}
		if (!found) {
			*lv = realloc(*lv, (k + 2) * sizeof(char *));
			if (!*lv) die("out of memory", NULL);
			(*lv)[k] = n->rtype[r];
			(*lv)[k + 1] = NULL;
		}
	}
	for (int i = 0; i < n->nkids; i++) collect_levels(n->sorted[i], pos + 1, country);
}

/* identifiers are unique within a country */
static void collect_ids(const bnode *n, const char ***ids, size_t *nids, size_t *cap) {
	if (n->mid) {
		if (*nids == *cap) {
			*cap = *cap ? 2 * *cap : 256;
			*ids = realloc(*ids, *cap * sizeof(char *));
			if (!*ids) die("out of memory", NULL);
		}
		(*ids)[(*nids)++] = n->mid;
	}
	for (int i = 0; i < n->nkids; i++) collect_ids(n->sorted[i], ids, nids, cap);
}

static void check_ids(const bnode *country) {
	const char **ids = NULL;
	size_t n = 0, cap = 0;
	collect_ids(country, &ids, &n, &cap);
	qsort(ids, n, sizeof(char *), cmp_str);
	for (size_t i = 1; i < n; i++) {
		if (!strcmp(ids[i - 1], ids[i])) {
			fprintf(stderr, "build_msgpack: id %s given twice in %s\n", ids[i], country->name);
			exit(1);
		}
	}
	free(ids);
}

static void compute_levels(bnode *country) {
	collect_levels(country, 1, country);
	for (int p = 0; p < country->nlevels; p++) {
		int k = 0;
		while (country->levels[p][k]) k++;
		qsort(country->levels[p], k, sizeof(char *), cmp_str);
	}
}

static void pack_cstr(msgpack_packer *pk, const char *s) {
	size_t n = strlen(s);
	msgpack_pack_str(pk, n);
	msgpack_pack_str_body(pk, s, n);
}

static void put_u32(char *p, uint32_t v) {
	p[0] = (char)(v & 0xff); p[1] = (char)((v >> 8) & 0xff);
	p[2] = (char)((v >> 16) & 0xff); p[3] = (char)((v >> 24) & 0xff);
}

static void self_check(const char *file, uint32_t nnodes, uint32_t ncaps) {
	int fd = open(file, O_RDONLY);
	if (fd < 0) die("cannot reopen", file);
	struct stat st;
	if (fstat(fd, &st) != 0) die("cannot stat", file);
	const char *base = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
	if (base == MAP_FAILED) die("cannot map", file);
	msgpack_unpacked up;
	msgpack_unpacked_init(&up);
	size_t off = 0;
	if (msgpack_unpack_next(&up, base, st.st_size, &off) != MSGPACK_UNPACK_SUCCESS || off != (size_t)st.st_size) {
		fprintf(stderr, "build_msgpack: self-check failed: not one complete MessagePack document\n");
		exit(1);
	}
	const msgpack_object *top = &up.data;
	if (top->type != MSGPACK_OBJECT_MAP || top->via.map.size != 5
	    || top->via.map.ptr[3].val.type != MSGPACK_OBJECT_ARRAY || top->via.map.ptr[3].val.via.array.size != nnodes
	    || top->via.map.ptr[4].val.type != MSGPACK_OBJECT_MAP || top->via.map.ptr[4].val.via.map.size != ncaps) {
		fprintf(stderr, "build_msgpack: self-check failed: unexpected structure\n");
		exit(1);
	}
	msgpack_unpacked_destroy(&up);
	munmap((void *)base, st.st_size);
	close(fd);
}

int main(int argc, char **argv) {
	if (argc != 4) {
		fprintf(stderr, "usage: build_msgpack <data_root> <postal_root> <output_file>\n");
		return 1;
	}
	const char *data_root = argv[1], *postal_root = argv[2], *out = argv[3];
	/* Format 3 when the data set directory carries the v3-languages marker. */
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
	uint32_t ncaps;
	bcap *caps = load_caps(postal_root, data_root, &ncaps);

	/* Breadth-first numbering; the children of each node get contiguous indices in name order. */
	bnode **order = xmalloc((size_t)total_nodes * sizeof(bnode *));
	uint32_t head = 0, tail = 0;
	order[tail++] = root;
	root->index = 0;
	while (head < tail) {
		bnode *n = order[head++];
		for (int i = 0; i < n->nkids; i++) {
			n->sorted[i]->index = tail;
			order[tail++] = n->sorted[i];
		}
	}

	/* Sections after the index, packed first to learn the offsets. */
	uint32_t *node_off = xmalloc((size_t)total_nodes * sizeof(uint32_t));
	uint32_t *cap_off = xmalloc((size_t)(ncaps ? ncaps : 1) * sizeof(uint32_t));
	msgpack_sbuffer s1, s2;
	msgpack_sbuffer_init(&s1);
	msgpack_sbuffer_init(&s2);
	msgpack_packer p1, p2;
	msgpack_packer_init(&p1, &s1, msgpack_sbuffer_write);
	msgpack_packer_init(&p2, &s2, msgpack_sbuffer_write);

	uint32_t ncountries;
	ccountry *countries = load_countries(data_root, root, &ncountries);
	for (int i = 0; i < root->nkids; i++) {
		for (uint32_t c = 0; c < ncountries; c++) {
			if (countries[c].idx == root->kids[i]->index) {
				root->kids[i]->is_country = 1;
				compute_levels(root->kids[i]);
				check_ids(root->kids[i]);
			}
		}
	}

	pack_cstr(&p1, "nodes");
	msgpack_pack_array(&p1, total_nodes);
	for (uint32_t i = 0; i < total_nodes; i++) {
		bnode *n = order[i];
		node_off[i] = (uint32_t)s1.size;   /* relative for now */
		msgpack_pack_map(&p1, (format3 ? 7 : 2) + (n->mname ? 1 : 0) + (n->mlang ? 1 : 0) + (n->nother ? 1 : 0) + (n->mid ? 1 : 0) + (n->npostal ? 1 : 0) + (n->is_country ? 1 : 0) + (n->nroles ? 1 : 0) + (n->nlevels ? 1 : 0));
		pack_cstr(&p1, "n");
		pack_cstr(&p1, n->name);
		pack_cstr(&p1, "c");
		msgpack_pack_array(&p1, n->nkids);
		for (int k = 0; k < n->nkids; k++) {
			msgpack_pack_uint32(&p1, n->kids[k]->index);
		}
		if (n->mname) {
			pack_cstr(&p1, "m");
			pack_cstr(&p1, n->mname);
		}
		if (n->mlang) {
			pack_cstr(&p1, "g");
			pack_cstr(&p1, n->mlang);
		}
		if (n->nother) {
			pack_cstr(&p1, "w");
			msgpack_pack_map(&p1, n->nother);
			for (int k = 0; k < n->nother; k++) {
				pack_cstr(&p1, n->olang[k]);
				pack_cstr(&p1, n->oname[k]);
			}
		}
		if (n->mid) {
			pack_cstr(&p1, "i");
			pack_cstr(&p1, n->mid);
		}
		if (n->nroles) {
			pack_cstr(&p1, "r");
			msgpack_pack_array(&p1, n->nroles);
			for (int r = 0; r < n->nroles; r++) {
				msgpack_pack_array(&p1, 2);
				pack_cstr(&p1, n->rtype[r]);
				pack_cstr(&p1, n->rcode[r]);
			}
		}
		if (n->npostal) {
			size_t zl = 0;
			for (int k = 0; k < n->npostal; k++) zl += strlen(n->postal[k]) + 1;
			char *zs = xmalloc(zl);
			zs[0] = 0;
			for (int k = 0; k < n->npostal; k++) {
				if (k) strcat(zs, ",");
				strcat(zs, n->postal[k]);
			}
			pack_cstr(&p1, "z");
			pack_cstr(&p1, zs);
			free(zs);
		}
		if (n->is_country) {
			compute_postal(n);
			msgpack_sbuffer qs;
			msgpack_sbuffer_init(&qs);
			msgpack_packer qp;
			msgpack_packer_init(&qp, &qs, msgpack_sbuffer_write);
			uint32_t *qoff = xmalloc((size_t)(ncpost ? ncpost : 1) * sizeof(uint32_t));
			size_t qhead = 4 + 4 * (size_t)ncpost;
			for (int k = 0; k < ncpost; k++) {
				qoff[k] = (uint32_t)(qhead + qs.size);
				msgpack_pack_array(&qp, 2);
				pack_cstr(&qp, cpost[k].code);
				msgpack_pack_array(&qp, cpost[k].npaths);
				for (int j = 0; j < cpost[k].npaths; j++) pack_cstr(&qp, cpost[k].paths[j]);
			}
			char *qbin = xmalloc(qhead + qs.size);
			put_u32(qbin, (uint32_t)ncpost);
			for (int k = 0; k < ncpost; k++) put_u32(qbin + 4 + 4 * (size_t)k, qoff[k]);
			memcpy(qbin + qhead, qs.data, qs.size);
			pack_cstr(&p1, "q");
			msgpack_pack_bin(&p1, qhead + qs.size);
			msgpack_pack_bin_body(&p1, qbin, qhead + qs.size);
			free(qbin);
			free(qoff);
			msgpack_sbuffer_destroy(&qs);
		}
		if (n->nlevels) {
			pack_cstr(&p1, "l");
			msgpack_pack_array(&p1, n->nlevels);
			for (int p = 0; p < n->nlevels; p++) {
				int k = 0;
				while (n->levels[p][k]) k++;
				msgpack_pack_array(&p1, k);
				for (int j = 0; j < k; j++) pack_cstr(&p1, n->levels[p][j]);
			}
		}
		if (format3) {
			char loc[2 * PATH_MAX];
			pack_cstr(&p1, "p");
			pack_cstr(&p1, "it");
			pack_cstr(&p1, "t");
			msgpack_pack_map(&p1, 2);
			pack_cstr(&p1, "de");
			localize(loc, n->name, &LANG_DE);
			pack_cstr(&p1, loc);
			pack_cstr(&p1, "fr");
			localize(loc, n->name, &LANG_FR);
			pack_cstr(&p1, loc);
			pack_cstr(&p1, "a");
			msgpack_pack_int64(&p1, lat_e4(n->rel));
			pack_cstr(&p1, "o");
			msgpack_pack_int64(&p1, lon_e4(n->rel));
			pack_cstr(&p1, "s");
			msgpack_pack_array(&p1, n->nkids);
			for (int k = 0; k < n->nkids; k++) {
				pack_cstr(&p1, n->sorted[k]->name);
			}
		}
	}
	pack_cstr(&p2, "caps");
	msgpack_pack_map(&p2, ncaps);
	for (uint32_t i = 0; i < ncaps; i++) {
		pack_cstr(&p2, caps[i].key);
		cap_off[i] = (uint32_t)s2.size;    /* relative for now */
		if (format2) {
			msgpack_pack_array(&p2, caps[i].npaths);
			for (int k = 0; k < caps[i].npaths; k++) pack_cstr(&p2, caps[i].paths[k]);
		}
		else {
			pack_cstr(&p2, caps[i].paths[0]);
		}
	}

	/* Header: map of 5, "format", "countries", "index" and the bin header. */
	size_t bin_len = 8 + 4 * (size_t)total_nodes + 8 * (size_t)ncaps;
	msgpack_sbuffer s0;
	msgpack_sbuffer_init(&s0);
	msgpack_packer p0;
	msgpack_packer_init(&p0, &s0, msgpack_sbuffer_write);
	msgpack_pack_map(&p0, 5);
	pack_cstr(&p0, "format");
	pack_cstr(&p0, format3 ? FORMAT_NAME_3 : (format2 ? FORMAT_NAME_2 : FORMAT_NAME_1));
	pack_cstr(&p0, "countries");
	msgpack_pack_map(&p0, ncountries);
	for (uint32_t i = 0; i < ncountries; i++) {
		pack_cstr(&p0, countries[i].code);
		msgpack_pack_uint32(&p0, countries[i].idx);
	}
	pack_cstr(&p0, "index");
	msgpack_pack_bin(&p0, bin_len);

	uint64_t base1 = s0.size + bin_len, base2 = base1 + s1.size;
	if (base2 + s2.size > UINT32_MAX) {
		fprintf(stderr, "build_msgpack: file larger than 4 GB is not supported\n");
		return 1;
	}
	char *bin = xmalloc(bin_len);
	put_u32(bin, total_nodes);
	put_u32(bin + 4, ncaps);
	for (uint32_t i = 0; i < total_nodes; i++) put_u32(bin + 8 + 4 * (size_t)i, (uint32_t)(base1 + node_off[i]));
	char *cp = bin + 8 + 4 * (size_t)total_nodes;
	for (uint32_t i = 0; i < ncaps; i++) {
		put_u32(cp + 8 * (size_t)i, caps[i].code);
		put_u32(cp + 8 * (size_t)i + 4, (uint32_t)(base2 + cap_off[i]));
	}

	char tmp[PATH_MAX];
	snprintf(tmp, sizeof tmp, "%s.tmp", out);
	FILE *f = fopen(tmp, "w");
	if (!f) die("cannot create", tmp);
	if (fwrite(s0.data, 1, s0.size, f) != s0.size || fwrite(bin, 1, bin_len, f) != bin_len
	    || fwrite(s1.data, 1, s1.size, f) != s1.size || fwrite(s2.data, 1, s2.size, f) != s2.size) {
		die("write failed", tmp);
	}
	if (fclose(f) != 0) die("close failed", tmp);
	self_check(tmp, total_nodes, ncaps);
	if (rename(tmp, out) != 0) die("rename failed", out);
	if (nodes_without_type) {
		fprintf(stderr, "build_msgpack: %d nodes without a metadata file (no type)\n", nodes_without_type);
	}
	fprintf(stderr, "build_msgpack: format %d, %u nodes, %u codes, %llu bytes -> %s\n",
		format3 ? 3 : (format2 ? 2 : 1), total_nodes, ncaps, (unsigned long long)(base2 + s2.size), out);
	return 0;
}
