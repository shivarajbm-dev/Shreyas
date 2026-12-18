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

  /* ---------- low-level request helper & static-host fallback ---------- */

  var DB_KEY = 'hc_complaints_db';
  var DEMO_TOKENS = {
    student: 'demo-student-token',
    admin:   'demo-admin-token'
  };
  var DEMO_CREDS = {
    student: { user: 'student', pass: 'student123' },
    admin:   { user: 'admin',   pass: 'admin123' }
  };
  var VALID_STATUSES = ['Pending', 'In progress', 'Resolved'];
  var SEED_COMPLAINTS = [
    { id: 1001, room: 101, category: 'Wi-Fi',      description: 'Wi-Fi not working',    status: 'Resolved' },
    { id: 1002, room: 204, category: 'Water',      description: 'Water supply issue',   status: 'Pending' },
    { id: 1003, room: 310, category: 'Electrical', description: 'Room fan not working', status: 'In progress' }
  ];
  var memoryDb = null;

  function cloneItems(items) {
    return items.map(function (c) {
      return {
        id: c.id,
        room: c.room,
        category: c.category,
        description: c.description,
        status: c.status
      };
    });
  }

  function readDb() {
    try {
      var raw = window.localStorage.getItem(DB_KEY);
      if (raw === null) {
        var seeded = cloneItems(SEED_COMPLAINTS);
        window.localStorage.setItem(DB_KEY, JSON.stringify(seeded));
        return seeded;
      }
      var parsed = JSON.parse(raw);
      if (Array.isArray(parsed)) return parsed;
    } catch (e) { /* fall back to in-memory store */ }
    if (!memoryDb) memoryDb = cloneItems(SEED_COMPLAINTS);
    return cloneItems(memoryDb);
  }

  function writeDb(items) {
    memoryDb = cloneItems(items);
    try {
      window.localStorage.setItem(DB_KEY, JSON.stringify(memoryDb));
    } catch (e) { /* ignore storage quota/privacy errors */ }
  }

  function parsePositiveInt(str) {
    return /^\d+$/.test(str) ? Number(str) : -1;
  }

  function isStaticHost() {
    if (typeof window === 'undefined' || !window.location) return false;
    return window.location.protocol === 'file:' ||
      /\.github\.io$/i.test(window.location.hostname || '');
  }

  function jsonRes(ok, status, data) {
    return { ok: ok, status: status, data: data };
  }

  // Mirrors the C backend routes in localStorage when no API server is present.
  function localRequest(method, url, body, auth) {
    var m = String(method || 'GET').toUpperCase();
    var path = String(url || '');
    var token = getToken();

    if (m === 'POST' && path === '/api/login') {
      var role = body && body.role;
      var cred = DEMO_CREDS[role];
      if (!cred || body.username !== cred.user || body.password !== cred.pass) {
        return jsonRes(false, 401, { error: 'invalid login' });
      }
      return jsonRes(true, 200, { ok: true, role: role, token: DEMO_TOKENS[role] });
    }

    if (auth && token !== DEMO_TOKENS.student && token !== DEMO_TOKENS.admin) {
      return jsonRes(false, 401, { error: 'login required' });
    }

    if (m === 'GET' && path === '/api/complaints') {
      return jsonRes(true, 200, readDb());
    }

    if (m === 'POST' && path === '/api/complaints') {
      var room = body ? Number(body.room) : -1;
      var category = body && body.category;
      var description = body && body.description;
      if (!isFinite(room) || room < 0 ||
          typeof category !== 'string' || typeof description !== 'string') {
        return jsonRes(false, 400, { error: 'invalid complaint' });
      }
      var items = readDb();
      var maxId = items.reduce(function (mx, c) {
        return Math.max(mx, Number(c.id) || 0);
      }, 1000);
      var nextId = maxId + 1;
      items.push({
        id: nextId,
        room: Math.floor(room),
        category: category,
        description: description,
        status: 'Pending'
      });
      writeDb(items);
      return jsonRes(true, 201, { id: nextId, status: 'Pending' });
    }

    if (m === 'GET' && path === '/api/stats') {
      var all = readDb();
      var pending = 0;
      var resolved = 0;
      all.forEach(function (c) {
        if (c.status === 'Pending') pending += 1;
        else if (c.status === 'Resolved') resolved += 1;
      });
      return jsonRes(true, 200, {
        total: all.length,
        pending: pending,
        resolved: resolved
      });
    }

    if (m === 'DELETE' && path === '/api/complaints/resolved') {
      if (token !== DEMO_TOKENS.admin) {
        return jsonRes(false, 401, { error: 'admin login required' });
      }
      var current = readDb();
      var kept = current.filter(function (c) { return c.status !== 'Resolved'; });
      writeDb(kept);
      return jsonRes(true, 200, { deleted: current.length - kept.length });
    }

    var putMatch = path.match(/^\/api\/complaints\/([^/]+)\/status$/);
    if (m === 'PUT' && putMatch) {
      if (token !== DEMO_TOKENS.admin) {
        return jsonRes(false, 401, { error: 'admin login required' });
      }
      var status = body && body.status;
      if (VALID_STATUSES.indexOf(status) === -1) {
        return jsonRes(false, 400, { error: 'invalid status' });
      }
      var putId = parsePositiveInt(decodeURIComponent(putMatch[1]));
      var list = readDb();
      var target = list.filter(function (c) { return c.id === putId; })[0];
      if (!target) {
        return jsonRes(false, 404, { error: 'not found' });
      }
      target.status = status;
      writeDb(list);
      return jsonRes(true, 200, { ok: true });
    }

    var getMatch = path.match(/^\/api\/complaints\/([^/]+)$/);
    if (m === 'GET' && getMatch) {
      var getId = parsePositiveInt(decodeURIComponent(getMatch[1]));
      var found = readDb().filter(function (c) { return c.id === getId; })[0];
      if (!found) {
        return jsonRes(false, 404, { error: 'not found' });
      }
      return jsonRes(true, 200, found);
    }

    return jsonRes(false, 404, { error: 'not found' });
  }

  function handleResponse(res, auth) {
    /* An authenticated call that comes back 401 means the stored token is
       missing/expired (e.g. the server restarted). Clear it and send the
       user back to the login page rather than showing an error. */
    if (res.status === 401 && auth) {
      clearSession();
      window.location.replace('index.html');
    }
    return res;
  }

  // Returns { ok, status, data } where data is parsed JSON (or null).
  function request(method, url, body, auth) {
    if (isStaticHost()) {
      return Promise.resolve(handleResponse(localRequest(method, url, body, auth), auth));
    }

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
        // Static servers without the C backend return non-JSON 404/405/501 responses.
        if (data === null && (res.status === 404 || res.status === 405 || res.status === 501)) {
          return handleResponse(localRequest(method, url, body, auth), auth);
        }
        return handleResponse({ ok: res.ok, status: res.status, data: data }, auth);
      });
    }).catch(function () {
      return handleResponse(localRequest(method, url, body, auth), auth);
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
