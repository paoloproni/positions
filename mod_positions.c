/* Single Apache module serving /positions, /tree and /italiancaps */

#include <string.h>
#include <httpd.h>
#include <http_log.h>
#include <http_protocol.h>
#include <http_config.h>
#include <ap_config.h>
#include "apr_buckets.h"
#include "apr_strings.h"
#include "apr_file_info.h"
#include "apr_file_io.h"
#include "apr_errno.h"
#include <unistd.h> // For readlink
#include <limits.h> // For PATH_MAX
#include <json-c/json.h>

module AP_MODULE_DECLARE_DATA positions_module;

/* ---- server configuration ---- */
typedef struct {
	const char *data_root;   /* filesystem root of the tree, NULL = default */
	const char *postal_root; /* filesystem root of the postal-code symlinks, NULL = default */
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
	positions_server_cfg *cfg = ap_get_module_config(cmd->server->module_config, &positions_module);
	cfg->data_root = arg;
	return NULL;
}

static const char *set_postal_root(cmd_parms *cmd, void *dummy, const char *arg) {
	positions_server_cfg *cfg = ap_get_module_config(cmd->server->module_config, &positions_module);
	cfg->postal_root = arg;
	return NULL;
}

static const char *data_root_of(const request_rec *request) {
	positions_server_cfg *cfg = ap_get_module_config(request->server->module_config, &positions_module);
	return cfg->data_root ? cfg->data_root : DEFAULT_DATA_ROOT;
}

static const char *postal_root_of(const request_rec *request) {
	positions_server_cfg *cfg = ap_get_module_config(request->server->module_config, &positions_module);
	return cfg->postal_root ? cfg->postal_root : DEFAULT_POSTAL_ROOT;
}

static const command_rec positions_cmds[] = {
	AP_INIT_TAKE1("PositionsDataRoot", set_data_root, NULL, RSRC_CONF,
		"Filesystem root of the geographical tree (default /tree)"),
	AP_INIT_TAKE1("PositionsPostalRoot", set_postal_root, NULL, RSRC_CONF,
		"Filesystem root of the postal-code symlinks (default /cap)"),
	{NULL}
};

/* ---- JSON error responses ---- */
/* Sends {"error":"<code>"} as application/json with the given HTTP status.
 * Returning OK after setting request->status keeps the status code while
 * preventing Apache from replacing the body with its HTML error page. */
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
/* Appends s to bb as a JSON string literal (with quotes).
 * Escapes " and \, and control characters below 0x20 as required by RFC 8259.
 * Bytes >= 0x80 are copied unchanged, so valid UTF-8 names (e.g. Forli with
 * accent) stay valid UTF-8 in the output. */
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

static int positions_handler(request_rec *request) {
	if (!request->handler || strcmp(request->handler, "positions")) {
		return DECLINED;
	}

	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	
	ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "positions is processing a request");
	
	// Assuming the base URL is /positions and we want to strip this from the request URI
	const char *base_path = "/positions";
	const char *request_path = request->uri;
	// Check if  the request URI starts with the positions
	if (strncmp(request_path, base_path, strlen(base_path)) == 0) {
		// Adjust the pointer to skip the the base path
		request_path += strlen(base_path);
		// Now request_path does not contain /positions anymore
	}
	else {
		// The request URI does not start with the expected base path
		return json_error(request, HTTP_NOT_FOUND);
	}

	// Check for directory traversal attempts
	if (strstr(request_path, "..") != NULL) {
		// Log the attempt, respond with an error, or handle as appropriate
		ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}
	
	// At this point, request_path should contain the directory
	request->content_type = "application/json";
	
	// Subpool for memory management
	apr_pool_t *pool;
	apr_dir_t *dir;
	apr_finfo_t dirent;
	apr_status_t rv;
	
	apr_pool_create(&pool, request->pool);
	
	// Open the directory
	const char *base_real_path = data_root_of(request);
	const char *request_real_path = apr_pstrcat(request->pool, base_real_path, request_path, NULL);
	ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "request real path %s", request_real_path);
	rv = apr_dir_open(&dir, request_real_path, pool);
	if (rv != APR_SUCCESS) {
		// Handle error
		return json_error(request, HTTP_NOT_FOUND);
	}
	
	// Use a bucket brigade to buffer output
	apr_bucket_brigade *bb = apr_brigade_create(pool, request->connection->bucket_alloc);
	apr_brigade_printf(bb, NULL, NULL, "[");
	
	int first = 1;
	while (apr_dir_read(&dirent, APR_FINFO_NAME | APR_FINFO_TYPE, dir) == APR_SUCCESS) {
		// Skip "." and ".." directories
		if (strcmp(dirent.name, ".") != 0 && strcmp(dirent.name, "..") != 0 && dirent.filetype == APR_DIR) {
			if (first) {
				first = 0;
			}
			else {
				apr_brigade_printf(bb, NULL, NULL, ", ");
			}
						
			// Append the directory name to the buffer
			brigade_put_json_string(bb, dirent.name);
		}
	}
	
	apr_brigade_printf(bb, NULL, NULL, "]");
	
	// Calculate the length of the brigade content
	apr_size_t len = 0;
	for (apr_bucket *b = APR_BRIGADE_FIRST(bb); b != APR_BRIGADE_SENTINEL(bb); b = APR_BUCKET_NEXT(b)) {
		if (!APR_BUCKET_IS_METADATA(b)) {
			const char *data;
			apr_size_t data_len;
			apr_bucket_read(b, &data, &data_len, APR_BLOCK_READ);
			len += data_len;
		}
	}
	
	// Set the Content-Length header
	apr_table_setn(request->headers_out, "Content-Length", apr_itoa(request->pool, len));
	
	// Send the brigade content
	ap_pass_brigade(request->output_filters, bb);
	
	// Close the directory and destroy the pool
	apr_dir_close(dir);
	apr_pool_destroy(pool);
	
	return OK;
}

/* ---- tree handler ---- */
// Prototype for the directory traversal function
static void traverse_directory(apr_pool_t *pool, json_object *jobj, const char *path, const char *prefix, const request_rec *request);

// Function to traverse directories and add to JSON object
static void traverse_directory(apr_pool_t *pool, json_object *jobj, const char *path, const char *prefix, const request_rec *request) {
	apr_dir_t *dir;
	apr_status_t rv;
	apr_finfo_t dirent;
	
	ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "I have to open %s", path);
	rv = apr_dir_open(&dir, path, pool);
	
	if (rv != APR_SUCCESS) {
		ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "Impossibile to open the base directory");
		return;
	}
	
	while (apr_dir_read(&dirent, APR_FINFO_NAME | APR_FINFO_TYPE, dir) == APR_SUCCESS) {
		if (dirent.filetype == APR_DIR) {
			// Skip "." and ".." directories
			if (strcmp(dirent.name, ".") == 0 || strcmp(dirent.name, "..") == 0) continue;
			
			json_object *sub_jobj = json_object_new_object(); // Create a new JSON object for this directory
			
			char *new_prefix = apr_pstrcat(pool, prefix, dirent.name, "/", NULL, request);
			json_object_object_add(jobj, dirent.name, sub_jobj); // Add the new directory JSON object to the parent
			
			// Recursively traverse subdirectories
			traverse_directory(pool, sub_jobj, apr_pstrcat(pool, path, "/", dirent.name, NULL), new_prefix, request);
		}
	}
	
	apr_dir_close(dir);
}

static int tree_handler(request_rec *request) {
	if (!request->handler || strcmp(request->handler, "tree")) {
		return DECLINED;
	}

	if (request->method_number != M_GET) {
		return json_error(request, HTTP_METHOD_NOT_ALLOWED);
	}
	
	ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "tree is processing a request");
	
	// URL prefix of this endpoint; unrelated to the PositionsDataRoot filesystem root
	const char *base_path = "/tree";
	const char *request_tree = request->uri;
	// Check if  the request URI starts with the positions
	if (strncmp(request_tree, base_path, strlen(base_path)) == 0) {
		// Adjust the pointer to skip the the base path
		request_tree += strlen(base_path);
		// Now request_path does not contain /tree anymore
	}
	else {
		// The request URI does not start with the expected base path
		return json_error(request, HTTP_NOT_FOUND);
	}
	// Check for directory traversal attempts
	if (strstr(request_tree, "..") != NULL) {
		// Log the attempt, respond with an error, or handle as appropriate
		ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}
	
	// Kick off the directory traversal from the request URI
	const char *base_real_path = data_root_of(request);
	const char *request_real_path = apr_pstrcat(request->pool, base_real_path, request_tree, NULL);
	
	// A path that does not exist (or is not a directory) is a 404
	apr_finfo_t finfo;
	if (apr_stat(&finfo, request_real_path, APR_FINFO_TYPE, request->pool) != APR_SUCCESS || finfo.filetype != APR_DIR) {
		return json_error(request, HTTP_NOT_FOUND);
	}
	
	json_object *response_jobj = json_object_new_object(); // Create the root JSON object
	
	traverse_directory(request->pool, response_jobj, request_real_path, "", request);
	
	// Convert the JSON object to a string
	const char *response_str = json_object_to_json_string_ext(response_jobj, JSON_C_TO_STRING_PRETTY);
	
	ap_set_content_type(request, "application/json");
	ap_rputs(response_str, request);
	
	json_object_put(response_jobj); // Free the JSON object
	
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
	
	ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "italiancaps is processing a request");
	
	// Assuming the base URL is /positions and we want to strip this from the request URI
	const char *base_path = "/italiancaps";
	const char *request_cap = request->uri;
	// Check if  the request URI starts with the positions
	if (strncmp(request_cap, base_path, strlen(base_path)) == 0) {
		// Adjust the pointer to skip the the base path
		request_cap += strlen(base_path);
	}
	else {
		// The request URI does not start with the expected base path
		return json_error(request, HTTP_NOT_FOUND);
	}

	// Check for directory traversal attempts
	if (strstr(request_cap, "..") != NULL) {
		// Log the attempt, respond with an error, or handle as appropriate
		ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "The URL contains ..");
		return json_error(request, HTTP_FORBIDDEN);
	}

	// An Italian postal code is exactly five digits; anything else is answered like a missing code
	if (request_cap[0] != '/' || strlen(request_cap + 1) != 5 || strspn(request_cap + 1, "0123456789") != 5) {
		return json_error(request, HTTP_NOT_FOUND);
	}

	// At this point, request_path should contain the CAP. Construct the full path to the symbolic link
	const char *dir = postal_root_of(request);
	char *symlink_path = apr_psprintf(request->pool, "%s/%s", dir, request_cap);
	
	// Buffer to store the resolved path
	char target_path[PATH_MAX];
	
	// Attempt to resolve the symbolic link
	ssize_t len = readlink(symlink_path, target_path, sizeof(target_path) - 1);
	if (len <= 0) {
		// The file is not a symbolic link or another error occurred
		return json_error(request, HTTP_NOT_FOUND);
	}
	target_path[len] = '\0'; // Null terminate the result
	const char *tree_base_path = data_root_of(request);
	const size_t tree_len = strlen(tree_base_path);
	if ((size_t)len > tree_len && strncmp(target_path, tree_base_path, tree_len) == 0) {
		char * adjusted_path = target_path + tree_len;
		// Send {"path":"<resolved path>"}; json-c escapes quotes, backslashes and control characters
		json_object *response_jobj = json_object_new_object();
		json_object_object_add(response_jobj, "path", json_object_new_string(adjusted_path));
		const char *response_str = json_object_to_json_string_ext(response_jobj, JSON_C_TO_STRING_PLAIN | JSON_C_TO_STRING_NOSLASHESCAPE);
		ap_set_content_type(request, "application/json");
		ap_rputs(response_str, request);
		json_object_put(response_jobj);
	}
	else {
		ap_log_rerror(__FILE__, __LINE__, APLOG_MODULE_INDEX, APLOG_NOTICE, APR_SUCCESS, request, "Symlink target %s does not start with the data root %s", target_path, tree_base_path);
		return json_error(request, HTTP_NOT_FOUND);
	}
	
	return OK;
}

static void positions_hooks(apr_pool_t *pool) {
    ap_hook_handler(positions_handler, NULL, NULL, APR_HOOK_MIDDLE);
    ap_hook_handler(tree_handler, NULL, NULL, APR_HOOK_MIDDLE);
    ap_hook_handler(italiancaps_handler, NULL, NULL, APR_HOOK_MIDDLE);
}

module AP_MODULE_DECLARE_DATA positions_module = {
        STANDARD20_MODULE_STUFF,
        NULL, // create per-dir config structures
        NULL, // merge per-dir config structures
        create_server_cfg, // create per-server config structures
        merge_server_cfg, // merge per-server config structures
        positions_cmds, // table of config file commands
        positions_hooks // register hooks
};
