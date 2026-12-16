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
#include <stdlib.h>    /* for getenv() */

/*
 * Default demo credentials (Global Constraints / PPT slides 19 & 23). Demo
 * only - not secure. They can be overridden at deploy time without changing
 * code via the STUDENT_USER/STUDENT_PASS/ADMIN_USER/ADMIN_PASS environment
 * variables; when unset, these demo defaults apply so the demo works
 * out of the box.
 */
#define DEF_STUDENT_USER "student"
#define DEF_STUDENT_PASS "student123"
#define DEF_ADMIN_USER   "admin"
#define DEF_ADMIN_PASS   "admin123"

/* Return the environment value for `name`, or `def` when unset/empty. */
static const char *env_or(const char *name, const char *def) {
  const char *v = getenv(name);
  return (v != NULL && v[0] != '\0') ? v : def;
}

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
    if (strcmp(user, env_or("ADMIN_USER", DEF_ADMIN_USER)) == 0 &&
        strcmp(pass, env_or("ADMIN_PASS", DEF_ADMIN_PASS)) == 0) {
      return g_admin_token;
    }
  } else if (strcmp(role, "student") == 0) {
    if (strcmp(user, env_or("STUDENT_USER", DEF_STUDENT_USER)) == 0 &&
        strcmp(pass, env_or("STUDENT_PASS", DEF_STUDENT_PASS)) == 0) {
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

int auth_is_valid(const char *bearer_token) {
  auth_ensure_init();
  if (bearer_token == NULL || bearer_token[0] == '\0') return 0;
  return (strcmp(bearer_token, g_admin_token) == 0 ||
          strcmp(bearer_token, g_student_token) == 0) ? 1 : 0;
}
