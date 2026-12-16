/*
 * auth.c - demo authentication for Hostel Connect.
 *
 * Credentials below are hard-coded for DEMONSTRATION ONLY (PPT slides 19 & 23)
 * and are NOT secure for production. Two roles exist: student and admin. At
 * first use the module generates a random token per role for the lifetime of
 * the process; auth_login hands back the matching role's token on correct
 * credentials, and auth_is_admin checks a presented token against the admin one.
 */

#include "auth.h"
#include "mongoose.h"  /* for mg_random_str() - a strong RNG source */

#include <string.h>

/* Demo credentials (Global Constraints). Demo only - not secure. */
#define STUDENT_USER "student"
#define STUDENT_PASS "student123"
#define ADMIN_USER   "admin"
#define ADMIN_PASS   "admin123"

/* Token buffers: TOKEN_SIZE-1 random alphanumeric chars + NUL. */
#define TOKEN_SIZE 49

static char g_admin_token[TOKEN_SIZE];
static char g_student_token[TOKEN_SIZE];
static int  g_initialized = 0;

/* Generate the two per-process tokens exactly once, on first use. */
static void auth_ensure_init(void) {
  if (!g_initialized) {
    mg_random_str(g_admin_token, sizeof(g_admin_token));
    mg_random_str(g_student_token, sizeof(g_student_token));
    g_initialized = 1;
  }
}

const char *auth_login(const char *role, const char *user, const char *pass) {
  auth_ensure_init();
  if (role == NULL || user == NULL || pass == NULL) return NULL;

  if (strcmp(role, "admin") == 0) {
    if (strcmp(user, ADMIN_USER) == 0 && strcmp(pass, ADMIN_PASS) == 0) {
      return g_admin_token;
    }
  } else if (strcmp(role, "student") == 0) {
    if (strcmp(user, STUDENT_USER) == 0 && strcmp(pass, STUDENT_PASS) == 0) {
      return g_student_token;
    }
  }
  return NULL;
}

int auth_is_admin(const char *bearer_token) {
  auth_ensure_init();
  if (bearer_token == NULL || bearer_token[0] == '\0') return 0;
  return strcmp(bearer_token, g_admin_token) == 0 ? 1 : 0;
}
