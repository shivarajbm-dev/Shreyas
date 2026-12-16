/*
 * db.h — SQLite data layer for Hostel Connect (interface).
 *
 * This module is the ONLY code that talks to SQLite. The complaint record has
 * exactly five fields exposed to callers: id, room, category, description,
 * status. Status is always one of: "Pending", "In progress", "Resolved".
 * Complaint ids start at 1001 and increase.
 *
 * All SQL is executed through prepared statements with sqlite3_bind_* — user
 * values are never concatenated into SQL text.
 */
#ifndef DB_H
#define DB_H

#ifdef __cplusplus
extern "C" {
#endif

/* Open (or create) the database file at `path` and create the `complaints`
 * table if it does not exist. Does NOT seed sample data. Returns 0 on success,
 * non-zero on failure. */
int  db_init(const char *path);

/* Insert the three PPT sample complaints (ids 1001, 1002, 1003) ONLY when the
 * table is currently empty. Safe to call on every startup. */
void db_seed_if_empty(void);

/* Insert a new complaint with status "Pending". The new id is computed as
 * SELECT COALESCE(MAX(id),1000)+1, so the first complaint is id 1001.
 * Returns the new id, or -1 on failure. */
int  db_add(int room, const char *category, const char *description);

/* Return a freshly allocated JSON array of all complaints (ordered by id).
 * Returns "[]" when the table is empty. Caller must free() the result.
 * Returns NULL only on allocation failure. */
char *db_list_json(void);

/* Return a freshly allocated JSON object for one complaint, or NULL if no
 * complaint with that id exists. Caller must free() the result. */
char *db_get_json(int id);

/* Update a complaint's status. Returns:
 *    0  on success,
 *   -1  if no complaint with that id exists (row unchanged),
 *   -2  if `status` is not one of the three allowed values (row unchanged). */
int  db_update_status(int id, const char *status);

/* Delete every complaint whose status is "Resolved". Returns the count deleted. */
int  db_delete_resolved(void);

/* Fill the dashboard counts. Any pointer may be NULL to skip that figure. */
void db_stats(int *total, int *pending, int *resolved);

#ifdef __cplusplus
}
#endif

#endif /* DB_H */
