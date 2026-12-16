/* ============================================================
   Hostel Connect — Admin dashboard logic
   Stats row, complaints table with per-row status dropdown,
   search by ID, delete resolved. Admin calls send the token.
   ============================================================ */

(function () {
  'use strict';

  // Redirect to index.html if not logged in as an admin.
  if (!window.HostelAPI.requireAuth('admin')) return;

  var STATUSES = ['Pending', 'In progress', 'Resolved'];

  var bodyEl    = document.getElementById('complaints-body');
  var msgEl     = document.getElementById('admin-msg');
  var searchId  = document.getElementById('search-id');
  var searchBtn = document.getElementById('search-btn');
  var clearBtn  = document.getElementById('clear-btn');
  var delBtn    = document.getElementById('delete-resolved-btn');

  var statTotal    = document.getElementById('stat-total');
  var statPending  = document.getElementById('stat-pending');
  var statResolved = document.getElementById('stat-resolved');

  /* ---------- helpers ---------- */

  function esc(s) {
    return String(s == null ? '' : s)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#39;');
  }

  function showMsg(text, kind) {
    msgEl.textContent = text;
    msgEl.className = 'msg msg-' + kind;
    if (kind === 'success' || kind === 'info') {
      setTimeout(function () { msgEl.className = 'msg hidden'; }, 3500);
    }
  }

  function statusSelect(id, current) {
    var opts = STATUSES.map(function (s) {
      var sel = (s.toLowerCase() === String(current).toLowerCase())
        ? ' selected' : '';
      return '<option value="' + esc(s) + '"' + sel + '>' + esc(s) + '</option>';
    }).join('');
    return '<select class="row-select" data-id="' + esc(id) + '">' + opts + '</select>';
  }

  function renderRows(items) {
    if (!items || items.length === 0) {
      bodyEl.innerHTML =
        '<tr><td colspan="5" class="empty-state">No complaints yet</td></tr>';
      return;
    }
    var sorted = items.slice().sort(function (a, b) { return a.id - b.id; });
    bodyEl.innerHTML = sorted.map(function (c) {
      return '' +
        '<tr>' +
          '<td class="col-id">#' + esc(c.id) + '</td>' +
          '<td>' + esc(c.room) + '</td>' +
          '<td>' + esc(c.category) + '</td>' +
          '<td class="col-desc">' + esc(c.description) + '</td>' +
          '<td>' + statusSelect(c.id, c.status) + '</td>' +
        '</tr>';
    }).join('');

    // Wire the per-row status dropdowns.
    var selects = bodyEl.querySelectorAll('select.row-select');
    Array.prototype.forEach.call(selects, function (sel) {
      sel.addEventListener('change', onStatusChange);
    });
  }

  /* ---------- data loads ---------- */

  function loadTable() {
    return window.getComplaints()
      .then(renderRows)
      .catch(function () {
        bodyEl.innerHTML =
          '<tr><td colspan="5" class="empty-state">' +
          'Could not load complaints.</td></tr>';
      });
  }

  function loadStats() {
    return window.getStats()
      .then(function (s) {
        statTotal.textContent    = (s && s.total != null)    ? s.total    : 0;
        statPending.textContent  = (s && s.pending != null)  ? s.pending  : 0;
        statResolved.textContent = (s && s.resolved != null) ? s.resolved : 0;
      })
      .catch(function () {
        statTotal.textContent = statPending.textContent =
          statResolved.textContent = '-';
      });
  }

  function refresh() {
    searchId.value = '';
    return Promise.all([loadTable(), loadStats()]);
  }

  /* ---------- actions ---------- */

  function onStatusChange(e) {
    var sel = e.target;
    var id = sel.getAttribute('data-id');
    var status = sel.value;
    sel.disabled = true;

    window.updateStatus(id, status)
      .then(function () {
        showMsg('Complaint #' + id + ' updated to "' + status + '".', 'success');
        return Promise.all([loadTable(), loadStats()]);
      })
      .catch(function (err) {
        showMsg((err && err.message) || 'Could not update status.', 'error');
        sel.disabled = false;
        // Reload so the dropdown reflects the real stored value.
        loadTable();
      });
  }

  function doSearch() {
    var id = searchId.value.trim();
    if (!id) { return loadTable(); }
    window.getComplaint(id)
      .then(function (c) {
        if (!c) {
          bodyEl.innerHTML =
            '<tr><td colspan="5" class="empty-state">Complaint #' +
            esc(id) + ' not found.</td></tr>';
          return;
        }
        renderRows([c]);
      })
      .catch(function (err) {
        showMsg((err && err.message) || 'Search failed.', 'error');
      });
  }

  function doDeleteResolved() {
    delBtn.disabled = true;
    window.deleteResolved()
      .then(function (res) {
        var n = (res && res.deleted != null) ? res.deleted : 0;
        showMsg(n + ' resolved complaint' + (n === 1 ? '' : 's') + ' deleted.',
          'info');
        return refresh();
      })
      .catch(function (err) {
        showMsg((err && err.message) || 'Could not delete resolved complaints.',
          'error');
      })
      .then(function () { delBtn.disabled = false; });
  }

  /* ---------- wire up ---------- */

  searchBtn.addEventListener('click', doSearch);
  searchId.addEventListener('keydown', function (e) {
    if (e.key === 'Enter') { e.preventDefault(); doSearch(); }
  });
  clearBtn.addEventListener('click', refresh);
  delBtn.addEventListener('click', doDeleteResolved);
  document.getElementById('logout-btn')
    .addEventListener('click', window.HostelAPI.logout);

  /* ---------- init ---------- */

  refresh();
})();
