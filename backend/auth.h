#ifndef AUTH_H
#define AUTH_H

/*
 * auth.h - demo authentication for Hostel Connect.
 *
 * Only this module knows the demo credentials and issues/validates tokens.
 * Credentials are hard-coded for DEMONSTRATION ONLY and are NOT secure for
 * production use (see README / PPT slide 23).
 */

/*
 * Validate demo credentials for the given role ("student" or "admin").
 * On success returns a pointer to that role's per-process session token
 * (a static string owned by this module - the caller must NOT free it).
 * Returns NULL when the role is unknown or the credentials are wrong.
 */
const char *auth_login(const char *role, const char *user, const char *pass);

/*
 * Returns 1 if bearer_token equals the current admin token, otherwise 0.
 * A NULL or empty token is never admin.
 */
int auth_is_admin(const char *bearer_token);

/*
 * Returns 1 if bearer_token is a currently valid session token for EITHER
 * role (student or admin), otherwise 0. Used to require a login on the
 * general API routes. A NULL or empty token is never valid.
 */
int auth_is_valid(const char *bearer_token);

#endif /* AUTH_H */
