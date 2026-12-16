/*
 * db.c — SQLite data layer for Hostel Connect (implementation).
 *
 * Every query uses sqlite3_prepare_v2 + sqlite3_bind_* so that user-supplied
 * values (room, category, description, status, id) are passed as bound
 * parameters and never concatenated into SQL text. JSON is assembled into a
 * dynamically grown buffer with the "       and \ (and control characters)
 * properly escaped, so descriptions containing apostrophes or quotes round-trip
 * as valid JSON.
 */
#include "db.h"

#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The single process-wide database handle. */
static sqlite3 *g_db = NULL;

/* The three (and only) valid status strings. */
static const char *const STATUS_PENDING     = "Pending";
static const char *const STATUS_IN_PROGRESS  = "In progress";
static const char *const STATUS_RESOLVED     = "Resolved";

/* ------------------------------------------------------------------ */
/* Growable string buffer for JSON assembly.                           */
/* ------------------------------------------------------------------ */

typedef struct {
    char  *data;
    size_t len;   /* bytes used, excluding the trailing NUL */
    size_t cap;   /* bytes allocated                        */
} strbuf;

static int sb_init(strbuf *sb) {
    sb->cap  = 256;
    sb->len  = 0;
    sb->data = (char *)malloc(sb->cap);
    if (!sb->data) return -1;
    sb->data[0] = '\0';
    return 0;
}

static int sb_ensure(strbuf *sb, size_t extra) {
    size_t need = sb->len + extra + 1; /* +1 for the trailing NUL */
    if (need > sb->cap) {
        size_t newcap = sb->cap;
        while (newcap < need) newcap *= 2;
        char *p = (char *)realloc(sb->data, newcap);
        if (!p) return -1;
        sb->data = p;
        sb->cap  = newcap;
    }
    return 0;
}

static int sb_putc(strbuf *sb, char c) {
    if (sb_ensure(sb, 1)) return -1;
    sb->data[sb->len++] = c;
    sb->data[sb->len]   = '\0';
    return 0;
}

static int sb_puts(strbuf *sb, const char *s) {
    size_t n = strlen(s);
    if (sb_ensure(sb, n)) return -1;
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
    return 0;
}

/* Append `s` with JSON string escaping (does not add the surrounding quotes). */
static int sb_put_escaped(strbuf *sb, const char *s) {
    if (!s) return 0;
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        switch (c) {
            case '"':  if (sb_puts(sb, "\\\"")) return -1; break;
            case '\\': if (sb_puts(sb, "\\\\")) return -1; break;
            case '\n': if (sb_puts(sb, "\\n"))  return -1; break;
            case '\r': if (sb_puts(sb, "\\r"))  return -1; break;
            case '\t': if (sb_puts(sb, "\\t"))  return -1; break;
            case '\b': if (sb_puts(sb, "\\b"))  return -1; break;
            case '\f': if (sb_puts(sb, "\\f"))  return -1; break;
            default:
                if (c < 0x20) {
                    char u[8];
                    snprintf(u, sizeof(u), "\\u%04x", c);
                    if (sb_puts(sb, u)) return -1;
                } else {
                    if (sb_putc(sb, (char)c)) return -1;
                }
        }
    }
    return 0;
}

/* Append one complaint as a JSON object:
 * {"id":..,"room":..,"category":"..","description":"..","status":".."} */
static int sb_put_complaint(strbuf *sb, int id, int room,
                            const char *category,
                            const char *description,
                            const char *status) {
    char num[32];

    if (sb_puts(sb, "{\"id\":")) return -1;
    snprintf(num, sizeof(num), "%d", id);
    if (sb_puts(sb, num)) return -1;

    if (sb_puts(sb, ",\"room\":")) return -1;
    snprintf(num, sizeof(num), "%d", room);
    if (sb_puts(sb, num)) return -1;

    if (sb_puts(sb, ",\"category\":\"")) return -1;
    if (sb_put_escaped(sb, category)) return -1;

    if (sb_puts(sb, "\",\"description\":\"")) return -1;
    if (sb_put_escaped(sb, description)) return -1;

    if (sb_puts(sb, "\",\"status\":\"")) return -1;
    if (sb_put_escaped(sb, status)) return -1;

    if (sb_puts(sb, "\"}")) return -1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static int status_is_valid(const char *status) {
    if (!status) return 0;
    return strcmp(status, STATUS_PENDING)    == 0 ||
           strcmp(status, STATUS_IN_PROGRESS) == 0 ||
           strcmp(status, STATUS_RESOLVED)    == 0;
}

/* Insert one fully-specified seed row. The id is computed with the same
 * COALESCE(MAX(id),1000)+1 rule as db_add, so on an empty table the three seed
 * rows become 1001, 1002, 1003 in call order. Returns 0 on success. */
static int seed_insert(int room, const char *category,
                       const char *description, const char *status) {
    static const char *sql =
        "INSERT INTO complaints (id, room, category, description, status) "
        "VALUES ((SELECT COALESCE(MAX(id),1000)+1 FROM complaints), ?, ?, ?, ?)";
    sqlite3_stmt *st = NULL;
    int rc;

    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_int (st, 1, room);
    sqlite3_bind_text(st, 2, category,    -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, description, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 4, status,      -1, SQLITE_STATIC);
    rc = sqlite3_step(st);
    sqlite3_finalize(st);
    return (rc == SQLITE_DONE) ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

int db_init(const char *path) {
    static const char *schema =
        "CREATE TABLE IF NOT EXISTS complaints ("
        "  id          INTEGER PRIMARY KEY,"
        "  room        INTEGER NOT NULL,"
        "  category    TEXT    NOT NULL,"
        "  description TEXT    NOT NULL,"
        "  status      TEXT    NOT NULL DEFAULT 'Pending',"
        "  created_at  TEXT    DEFAULT (datetime('now'))"
        ");";
    char *errmsg = NULL;

    if (g_db) {                 /* re-init: close the previous handle first */
        sqlite3_close(g_db);
        g_db = NULL;
    }
    if (sqlite3_open(path, &g_db) != SQLITE_OK) {
        if (g_db) { sqlite3_close(g_db); g_db = NULL; }
        return 1;
    }
    if (sqlite3_exec(g_db, schema, NULL, NULL, &errmsg) != SQLITE_OK) {
        if (errmsg) sqlite3_free(errmsg);
        return 2;
    }
    return 0;
}

void db_seed_if_empty(void) {
    sqlite3_stmt *st = NULL;
    int count = -1;

    if (!g_db) return;

    if (sqlite3_prepare_v2(g_db, "SELECT COUNT(*) FROM complaints",
                           -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) count = sqlite3_column_int(st, 0);
        sqlite3_finalize(st);
    }
    if (count != 0) return;     /* only seed a genuinely empty table */

    /* Mirror the PPT sample complaints (ids 1001, 1002, 1003). */
    seed_insert(101, "Wi-Fi",      "Wi-Fi not working",   STATUS_RESOLVED);
    seed_insert(204, "Water",      "Water supply issue",  STATUS_PENDING);
    seed_insert(310, "Electrical", "Room fan not working", STATUS_IN_PROGRESS);
}

int db_add(int room, const char *category, const char *description) {
    static const char *sql =
        "INSERT INTO complaints (id, room, category, description) "
        "VALUES ((SELECT COALESCE(MAX(id),1000)+1 FROM complaints), ?, ?, ?)";
    sqlite3_stmt *st = NULL;
    int rc;

    if (!g_db) return -1;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_int (st, 1, room);
    sqlite3_bind_text(st, 2, category    ? category    : "", -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, description ? description : "", -1, SQLITE_STATIC);
    rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) return -1;
    return (int)sqlite3_last_insert_rowid(g_db);
}

char *db_list_json(void) {
    static const char *sql =
        "SELECT id, room, category, description, status "
        "FROM complaints ORDER BY id";
    sqlite3_stmt *st = NULL;
    strbuf sb;
    int first = 1;

    if (sb_init(&sb)) return NULL;
    if (sb_putc(&sb, '[')) { free(sb.data); return NULL; }

    if (g_db &&
        sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            int id   = sqlite3_column_int(st, 0);
            int room = sqlite3_column_int(st, 1);
            const char *cat  = (const char *)sqlite3_column_text(st, 2);
            const char *desc = (const char *)sqlite3_column_text(st, 3);
            const char *stat = (const char *)sqlite3_column_text(st, 4);

            if (!first && sb_putc(&sb, ',')) { goto fail; }
            first = 0;
            if (sb_put_complaint(&sb, id, room, cat, desc, stat)) { goto fail; }
        }
        sqlite3_finalize(st);
        st = NULL;
    }

    if (sb_putc(&sb, ']')) { free(sb.data); return NULL; }
    return sb.data;             /* caller frees */

fail:
    if (st) sqlite3_finalize(st);
    free(sb.data);
    return NULL;
}

char *db_get_json(int id) {
    static const char *sql =
        "SELECT id, room, category, description, status "
        "FROM complaints WHERE id = ?";
    sqlite3_stmt *st = NULL;
    char *result = NULL;

    if (!g_db) return NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;
    sqlite3_bind_int(st, 1, id);

    if (sqlite3_step(st) == SQLITE_ROW) {
        strbuf sb;
        if (sb_init(&sb) == 0) {
            int cid  = sqlite3_column_int(st, 0);
            int room = sqlite3_column_int(st, 1);
            const char *cat  = (const char *)sqlite3_column_text(st, 2);
            const char *desc = (const char *)sqlite3_column_text(st, 3);
            const char *stat = (const char *)sqlite3_column_text(st, 4);

            if (sb_put_complaint(&sb, cid, room, cat, desc, stat) == 0) {
                result = sb.data;   /* caller frees */
            } else {
                free(sb.data);
            }
        }
    }
    sqlite3_finalize(st);
    return result;                   /* NULL if not found */
}

int db_update_status(int id, const char *status) {
    static const char *sql = "UPDATE complaints SET status = ? WHERE id = ?";
    sqlite3_stmt *st = NULL;
    int rc;

    if (!status_is_valid(status)) return -2;   /* reject, leave row unchanged */
    if (!g_db) return -1;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_text(st, 1, status, -1, SQLITE_STATIC);
    sqlite3_bind_int (st, 2, id);
    rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) return -1;
    if (sqlite3_changes(g_db) == 0) return -1; /* no such id */
    return 0;
}

int db_delete_resolved(void) {
    static const char *sql = "DELETE FROM complaints WHERE status = ?";
    sqlite3_stmt *st = NULL;

    if (!g_db) return 0;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, STATUS_RESOLVED, -1, SQLITE_STATIC);
    sqlite3_step(st);
    sqlite3_finalize(st);
    return sqlite3_changes(g_db);
}

void db_stats(int *total, int *pending, int *resolved) {
    static const char *sql =
        "SELECT "
        "  COUNT(*), "
        "  SUM(CASE WHEN status = 'Pending'  THEN 1 ELSE 0 END), "
        "  SUM(CASE WHEN status = 'Resolved' THEN 1 ELSE 0 END) "
        "FROM complaints";
    sqlite3_stmt *st = NULL;

    if (total)    *total    = 0;
    if (pending)  *pending  = 0;
    if (resolved) *resolved = 0;

    if (!g_db) return;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK) return;
    if (sqlite3_step(st) == SQLITE_ROW) {
        if (total)    *total    = sqlite3_column_int(st, 0);
        if (pending)  *pending  = sqlite3_column_int(st, 1);
        if (resolved) *resolved = sqlite3_column_int(st, 2);
    }
    sqlite3_finalize(st);
}
