/*
 * main.c - Hostel Connect HTTP server.
 *
 * One C program that *is* the web server: it serves the static front-end from
 * frontend/ and exposes a JSON REST API backed by SQLite (via db.*). It holds
 * no SQL and no password strings directly - those live in db.* and auth.*.
 *
 * Routes (see IMPLEMENTATION_PLAN.md "API Design"):
 *   POST   /api/login                    -> {ok,role,token} | 401
 *   GET    /api/complaints               -> [ {...}, ... ]
 *   GET    /api/complaints/{id}          -> {...} | 404
 *   POST   /api/complaints               -> 201 {id,status:"Pending"}
 *   PUT    /api/complaints/{id}/status   -> (admin) {ok} | 400 | 404
 *   DELETE /api/complaints/resolved      -> (admin) {deleted:N}
 *   GET    /api/stats                    -> {total,pending,resolved}
 *   (anything else)                      -> static file from frontend/
 */

#include "mongoose.h"
#include "db.h"
#include "auth.h"

#include <stdlib.h>
#include <string.h>

#define JSON_CT "Content-Type: application/json\r\n"

/* Where the static front-end lives, relative to the server's working dir. */
static const char *s_root_dir = "frontend";

/* --- small helpers -------------------------------------------------------- */

/* Parse a non-negative integer out of a zero-copy URI capture.
 * Returns -1 if the slice is empty or contains a non-digit. */
static int cap_to_int(struct mg_str s) {
  int v = 0;
  size_t i;
  if (s.len == 0) return -1;
  for (i = 0; i < s.len; i++) {
    char ch = s.buf[i];
    if (ch < '0' || ch > '9') return -1;
    v = v * 10 + (ch - '0');
  }
  return v;
}

/* Extract the token from an "Authorization: Bearer <token>" header into out.
 * Leaves out as an empty string when the header is missing or malformed. */
static void extract_bearer(struct mg_http_message *hm, char *out, size_t out_sz) {
  struct mg_str *h = mg_http_get_header(hm, "Authorization");
  const char *prefix = "Bearer ";
  size_t plen = 7; /* strlen("Bearer ") */
  out[0] = '\0';
  if (h == NULL || h->len <= plen) return;
  if (strncmp(h->buf, prefix, plen) != 0) return;
  {
    size_t tl = h->len - plen;
    if (tl >= out_sz) tl = out_sz - 1;
    memcpy(out, h->buf + plen, tl);
    out[tl] = '\0';
  }
}

/* Reply 401 and return 0 unless the request carries a valid admin token. */
static int require_admin(struct mg_connection *c, struct mg_http_message *hm) {
  char token[128];
  extract_bearer(hm, token, sizeof(token));
  if (!auth_is_admin(token)) {
    mg_http_reply(c, 401, JSON_CT, "{\"error\":\"admin login required\"}");
    return 0;
  }
  return 1;
}

/* Reply 401 and return 0 unless the request carries a valid session token
 * for either role (student or admin). Used to gate the general API routes
 * so the app can only be used after logging in. */
static int require_login(struct mg_connection *c, struct mg_http_message *hm) {
  char token[128];
  extract_bearer(hm, token, sizeof(token));
  if (!auth_is_valid(token)) {
    mg_http_reply(c, 401, JSON_CT, "{\"error\":\"login required\"}");
    return 0;
  }
  return 1;
}

/* --- route handlers ------------------------------------------------------- */

static void handle_login(struct mg_connection *c, struct mg_http_message *hm) {
  char *role = mg_json_get_str(hm->body, "$.role");
  char *user = mg_json_get_str(hm->body, "$.username");
  char *pass = mg_json_get_str(hm->body, "$.password");
  const char *token = auth_login(role, user, pass);

  if (token == NULL) {
    mg_http_reply(c, 401, JSON_CT, "{\"error\":\"invalid login\"}");
  } else {
    /* role is one of "student"/"admin" and token is alphanumeric here,
     * so neither needs JSON escaping. */
    mg_http_reply(c, 200, JSON_CT,
                  "{\"ok\":true,\"role\":\"%s\",\"token\":\"%s\"}", role, token);
  }

  mg_free(role);
  mg_free(user);
  mg_free(pass);
}

static void handle_list(struct mg_connection *c) {
  char *json = db_list_json();
  mg_http_reply(c, 200, JSON_CT, "%s", json != NULL ? json : "[]");
  free(json);
}

static void handle_get_one(struct mg_connection *c, int id) {
  char *json = (id < 0) ? NULL : db_get_json(id);
  if (json == NULL) {
    mg_http_reply(c, 404, JSON_CT, "{\"error\":\"not found\"}");
  } else {
    mg_http_reply(c, 200, JSON_CT, "%s", json);
    free(json);
  }
}

static void handle_add(struct mg_connection *c, struct mg_http_message *hm) {
  long room = mg_json_get_long(hm->body, "$.room", -1);
  char *category = mg_json_get_str(hm->body, "$.category");
  char *description = mg_json_get_str(hm->body, "$.description");

  if (room < 0 || category == NULL || description == NULL) {
    mg_http_reply(c, 400, JSON_CT, "{\"error\":\"invalid complaint\"}");
  } else {
    int id = db_add((int) room, category, description);
    if (id < 0) {
      mg_http_reply(c, 500, JSON_CT, "{\"error\":\"could not add complaint\"}");
    } else {
      mg_http_reply(c, 201, JSON_CT, "{\"id\":%d,\"status\":\"Pending\"}", id);
    }
  }

  mg_free(category);
  mg_free(description);
}

static void handle_update_status(struct mg_connection *c,
                                 struct mg_http_message *hm, int id) {
  char *status = mg_json_get_str(hm->body, "$.status");
  if (status == NULL) {
    mg_http_reply(c, 400, JSON_CT, "{\"error\":\"invalid status\"}");
  } else {
    int rc = db_update_status(id, status);
    if (rc == -1) {
      mg_http_reply(c, 404, JSON_CT, "{\"error\":\"not found\"}");
    } else if (rc == -2) {
      mg_http_reply(c, 400, JSON_CT, "{\"error\":\"invalid status\"}");
    } else {
      mg_http_reply(c, 200, JSON_CT, "{\"ok\":true}");
    }
  }
  mg_free(status);
}

static void handle_delete_resolved(struct mg_connection *c) {
  int n = db_delete_resolved();
  mg_http_reply(c, 200, JSON_CT, "{\"deleted\":%d}", n);
}

static void handle_stats(struct mg_connection *c) {
  int total = 0, pending = 0, resolved = 0;
  db_stats(&total, &pending, &resolved);
  mg_http_reply(c, 200, JSON_CT,
                "{\"total\":%d,\"pending\":%d,\"resolved\":%d}",
                total, pending, resolved);
}

/* --- event handler / router ---------------------------------------------- */

static void fn(struct mg_connection *c, int ev, void *ev_data) {
  if (ev != MG_EV_HTTP_MSG) return;

  struct mg_http_message *hm = (struct mg_http_message *) ev_data;
  struct mg_str caps[2]; /* one wildcard + terminator */

  int is_get    = mg_strcmp(hm->method, mg_str("GET")) == 0;
  int is_post   = mg_strcmp(hm->method, mg_str("POST")) == 0;
  int is_put    = mg_strcmp(hm->method, mg_str("PUT")) == 0;
  int is_delete = mg_strcmp(hm->method, mg_str("DELETE")) == 0;

  if (is_post && mg_match(hm->uri, mg_str("/api/login"), NULL)) {
    handle_login(c, hm);

  } else if (is_get && mg_match(hm->uri, mg_str("/api/complaints"), NULL)) {
    if (require_login(c, hm)) handle_list(c);

  } else if (is_post && mg_match(hm->uri, mg_str("/api/complaints"), NULL)) {
    if (require_login(c, hm)) handle_add(c, hm);

  } else if (is_get && mg_match(hm->uri, mg_str("/api/stats"), NULL)) {
    if (require_login(c, hm)) handle_stats(c);

  } else if (is_delete &&
             mg_match(hm->uri, mg_str("/api/complaints/resolved"), NULL)) {
    if (require_admin(c, hm)) handle_delete_resolved(c);

  } else if (is_put &&
             mg_match(hm->uri, mg_str("/api/complaints/*/status"), caps)) {
    if (require_admin(c, hm)) handle_update_status(c, hm, cap_to_int(caps[0]));

  } else if (is_get && mg_match(hm->uri, mg_str("/api/complaints/*"), caps)) {
    if (require_login(c, hm)) handle_get_one(c, cap_to_int(caps[0]));

  } else if (mg_match(hm->uri, mg_str("/api/#"), NULL)) {
    /* Any other /api/* path or unsupported method -> JSON 404. */
    mg_http_reply(c, 404, JSON_CT, "{\"error\":\"not found\"}");

  } else {
    /* Everything else: serve the static front-end. */
    struct mg_http_serve_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.root_dir = s_root_dir;
    mg_http_serve_dir(c, hm, &opts);
  }
}

int main(void) {
  const char *port = getenv("PORT");
  const char *db_path = getenv("DB_PATH");
  char url[64];
  struct mg_mgr mgr;

  if (port == NULL || port[0] == '\0') port = "8000";
  if (db_path == NULL || db_path[0] == '\0') db_path = "hostel.db";

  mg_log_set(MG_LL_INFO);

  if (db_init(db_path) != 0) {
    MG_ERROR(("Failed to open database: %s", db_path));
    return 1;
  }
  db_seed_if_empty();

  mg_snprintf(url, sizeof(url), "http://0.0.0.0:%s", port);

  mg_mgr_init(&mgr);
  if (mg_http_listen(&mgr, url, fn, NULL) == NULL) {
    MG_ERROR(("Cannot listen on %s - is the port in use?", url));
    mg_mgr_free(&mgr);
    return 1;
  }
  MG_INFO(("Hostel Connect server listening on %s (db=%s)", url, db_path));

  for (;;) {
    mg_mgr_poll(&mgr, 1000);
  }

  mg_mgr_free(&mgr); /* not reached */
  return 0;
}
