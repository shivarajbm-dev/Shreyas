/* ============================================================
   Hostel Connect — API helpers
   Thin wrapper around fetch() for the C backend JSON REST API.
   All helpers are attached to window so the page scripts can use them.
   Token + role are kept in sessionStorage after login.
   ============================================================ */

(function () {
  'use strict';

  var TOKEN_KEY = 'hc_token';
  var ROLE_KEY  = 'hc_role';

  /* ---------- session storage ---------- */

  function setSession(role, token) {
    sessionStorage.setItem(ROLE_KEY, role);
    sessionStorage.setItem(TOKEN_KEY, token);
  }

  function getToken() { return sessionStorage.getItem(TOKEN_KEY); }
  function getRole()  { return sessionStorage.getItem(ROLE_KEY); }

  function clearSession() {
    sessionStorage.removeItem(TOKEN_KEY);
    sessionStorage.removeItem(ROLE_KEY);
  }

  /* Pages that need a login call this; redirects to index.html when
     no token/role is present, or when the role does not match. */
  function requireAuth(role) {
    var token = getToken();
    var r = getRole();
    if (!token || !r || (role && r !== role)) {
      window.location.replace('index.html');
      return false;
    }
    return true;
  }

  function logout() {
    clearSession();
    window.location.replace('index.html');
  }

  /* ---------- low-level request helper ---------- */

  // Returns { ok, status, data } where data is parsed JSON (or null).
  function request(method, url, body, auth) {
    var opts = { method: method, headers: {} };
    if (body !== undefined && body !== null) {
      opts.headers['Content-Type'] = 'application/json';
      opts.body = JSON.stringify(body);
    }
    if (auth) {
      var token = getToken();
      if (token) opts.headers['Authorization'] = 'Bearer ' + token;
    }
    return fetch(url, opts).then(function (res) {
      return res.text().then(function (txt) {
        var data = null;
        if (txt) {
          try { data = JSON.parse(txt); } catch (e) { data = null; }
        }
        /* An authenticated call that comes back 401 means the stored token is
           missing/expired (e.g. the server restarted). Clear it and send the
           user back to the login page rather than showing an error. */
        if (res.status === 401 && auth) {
          clearSession();
          window.location.replace('index.html');
        }
        return { ok: res.ok, status: res.status, data: data };
      });
    });
  }

  /* ---------- API helpers (the public contract) ---------- */

  // POST /api/login -> { ok, role, token } or 401
  // Resolves with the parsed object on success; rejects with an Error on failure.
  function login(role, username, password) {
    return request('POST', '/api/login', {
      role: role, username: username, password: password
    }).then(function (res) {
      if (res.ok && res.data && res.data.ok && res.data.token) {
        setSession(res.data.role || role, res.data.token);
        return res.data;
      }
      var err = new Error(
        (res.data && (res.data.error || res.data.message)) ||
        'Invalid username or password'
      );
      err.status = res.status;
      throw err;
    });
  }

  // GET /api/complaints -> [ {id,room,category,description,status}, ... ]
  function getComplaints() {
    return request('GET', '/api/complaints', null, true).then(function (res) {
      if (res.ok && Array.isArray(res.data)) return res.data;
      if (res.ok && res.data == null) return [];
      throw mkError(res, 'Could not load complaints');
    });
  }

  // GET /api/complaints/{id} -> one object, or null if 404 / not found
  function getComplaint(id) {
    return request('GET', '/api/complaints/' + encodeURIComponent(id), null, true)
      .then(function (res) {
        if (res.status === 404) return null;
        if (res.ok && res.data && typeof res.data.id !== 'undefined') return res.data;
        if (res.status === 200 && res.data === null) return null;
        throw mkError(res, 'Could not fetch complaint');
      });
  }

  // POST /api/complaints -> { id, status }
  function submitComplaint(room, category, description) {
    return request('POST', '/api/complaints', {
      room: Number(room), category: category, description: description
    }, true).then(function (res) {
      if (res.ok && res.data && typeof res.data.id !== 'undefined') return res.data;
      throw mkError(res, 'Could not submit complaint');
    });
  }

  // PUT /api/complaints/{id}/status  (admin, needs Authorization header)
  function updateStatus(id, status) {
    return request('PUT', '/api/complaints/' + encodeURIComponent(id) + '/status',
      { status: status }, true
    ).then(function (res) {
      if (res.ok) return res.data || { ok: true };
      throw mkError(res, 'Could not update status');
    });
  }

  // DELETE /api/complaints/resolved  (admin, needs Authorization header)
  function deleteResolved() {
    return request('DELETE', '/api/complaints/resolved', null, true)
      .then(function (res) {
        if (res.ok) return res.data || { deleted: 0 };
        throw mkError(res, 'Could not delete resolved complaints');
      });
  }

  // GET /api/stats -> { total, pending, resolved }
  function getStats() {
    return request('GET', '/api/stats', null, true).then(function (res) {
      if (res.ok && res.data) return res.data;
      throw mkError(res, 'Could not load stats');
    });
  }

  function mkError(res, fallback) {
    var err = new Error(
      (res.data && (res.data.error || res.data.message)) || fallback
    );
    err.status = res.status;
    return err;
  }

  /* ---------- expose on window ---------- */

  window.HostelAPI = {
    login: login,
    getComplaints: getComplaints,
    getComplaint: getComplaint,
    submitComplaint: submitComplaint,
    updateStatus: updateStatus,
    deleteResolved: deleteResolved,
    getStats: getStats,
    requireAuth: requireAuth,
    logout: logout,
    getRole: getRole,
    getToken: getToken
  };

  /* Also expose the helpers individually for convenience. */
  window.login = login;
  window.getComplaints = getComplaints;
  window.getComplaint = getComplaint;
  window.submitComplaint = submitComplaint;
  window.updateStatus = updateStatus;
  window.deleteResolved = deleteResolved;
  window.getStats = getStats;
})();
