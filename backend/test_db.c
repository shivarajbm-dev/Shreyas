/*
 * test_db.c — unit test for the SQLite data layer (Task 2).
 *
 * Uses a fresh temp DB file (removed before and after) and drives the db_*
 * API through the scenario pinned in the plan, covering Review Focus #1
 * (empty database) and #5 (special characters in a description).
 *
 * Build & run (from backend/):
 *     gcc -W -Wall -o test_db test_db.c db.c -lsqlite3 && ./test_db
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "db.h"

int main(void) {
    const char *db_path = "test_db_tmp.db";

    /* Start from a guaranteed-fresh database file. */
    remove(db_path);

    assert(db_init(db_path) == 0);

    /* Review Focus #1: a fresh (empty) database lists as "[]", not NULL/crash. */
    char *empty = db_list_json();
    assert(empty != NULL);
    assert(strcmp(empty, "[]") == 0);
    free(empty);

    /* Review Focus #5: a description with apostrophes round-trips intact, and
     * the first complaint gets id 1001. */
    int id = db_add(204, "Electrical", "Room's fan won't work");
    assert(id == 1001);

    char *obj = db_get_json(1001);
    assert(obj != NULL);
    assert(strstr(obj, "Room's fan won't work") != NULL);
    free(obj);

    /* Invalid status is rejected (-2) and must not change the row. */
    assert(db_update_status(1001, "Bananas") == -2);

    /* A valid status is accepted (0). */
    assert(db_update_status(1001, "Resolved") == 0);

    /* Exactly one Resolved complaint is deleted. */
    assert(db_delete_resolved() == 1);

    /* Back to empty. */
    char *empty_again = db_list_json();
    assert(empty_again != NULL);
    assert(strcmp(empty_again, "[]") == 0);
    free(empty_again);

    printf("ALL DB TESTS PASSED\n");

    /* Clean up the temp database file. */
    remove(db_path);
    return 0;
}
