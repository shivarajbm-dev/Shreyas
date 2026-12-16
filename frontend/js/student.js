/* ============================================================
   Hostel Connect — Student portal logic
   Submit a complaint, list all complaints, track one by ID.
   ============================================================ */

(function () {
  'use strict';

  // Redirect to index.html if not logged in as a student.
  if (!window.HostelAPI.requireAuth('student')) return;

  var listEl    = document.getElementById('complaints-list');
  var form      = document.getElementById('complaint-form');
  var submitMsg = document.getElementById('submit-msg');
  var trackId   = document.getElementById('track-id');
  var trackBtn  = document.getElementById('track-btn');
  var trackRes  = document.getElementById('track-result');

  /* ---------- helpers ---------- */

  // Escape text before putting it into innerHTML.
  function esc(s) {
    return String(s == null ? '' : s)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#39;');
  }

  // Map a status string to a pill CSS class.
  function pillClass(status) {
    var s = String(status || '').toLowerCase();
    if (s === 'resolved') return 'pill pill-resolved';
    if (s === 'in progress') return 'pill pill-in-progress';
    return 'pill pill-pending';
  }

  function pill(status) {
    return '<span class="' + pillClass(status) + '">' + esc(status) + '</span>';
  }

  function showMsg(el, text, kind) {
    el.textContent = text;
    el.className = 'msg msg-' + kind;
  }

  /* ---------- render the list ---------- */

  function renderList(items) {
    if (!items || items.length === 0) {
      listEl.innerHTML = '<div class="empty-state">No complaints yet</div>';
      return;
    }
    // Newest first.
    var sorted = items.slice().sort(function (a, b) { return b.id - a.id; });
    var html = sorted.map(function (c) {
      return '' +
        '<div class="complaint-item">' +
          '<div class="ci-main">' +
            '<p class="ci-desc">' + esc(c.description) + '</p>' +
            '<p class="ci-meta">Complaint #' + esc(c.id) +
              ' &middot; Room ' + esc(c.room) +
              ' &middot; ' + esc(c.category) + '</p>' +
          '</div>' +
          pill(c.status) +
        '</div>';
    }).join('');
    listEl.innerHTML = html;
  }

  function loadList() {
    return window.getComplaints()
      .then(renderList)
      .catch(function () {
        listEl.innerHTML =
          '<div class="empty-state">Could not load complaints. Try again.</div>';
      });
  }

  /* ---------- submit ---------- */

  form.addEventListener('submit', function (e) {
    e.preventDefault();
    submitMsg.className = 'msg hidden';

    var room = document.getElementById('room').value;
    var category = document.getElementById('category').value;
    var description = document.getElementById('description').value.trim();

    if (!room || !description) {
      showMsg(submitMsg, 'Please fill in a room number and a description.', 'error');
      return;
    }

    var btn = form.querySelector('button[type="submit"]');
    btn.disabled = true;
    btn.textContent = 'Submitting...';

    window.submitComplaint(room, category, description)
      .then(function (res) {
        showMsg(submitMsg,
          'Complaint submitted. Your complaint ID is #' + res.id +
          ' (' + (res.status || 'Pending') + ').', 'success');
        form.reset();
        return loadList();
      })
      .catch(function (err) {
        showMsg(submitMsg,
          (err && err.message) || 'Could not submit complaint.', 'error');
      })
      .then(function () {
        btn.disabled = false;
        btn.textContent = 'Submit complaint';
      });
  });

  /* ---------- track by id ---------- */

  function doTrack() {
    var id = trackId.value.trim();
    trackRes.classList.remove('hidden');
    if (!id) {
      trackRes.innerHTML =
        '<span class="msg msg-error">Enter a complaint ID to track.</span>';
      return;
    }
    trackRes.innerHTML = '<span class="muted">Searching...</span>';

    window.getComplaint(id)
      .then(function (c) {
        if (!c) {
          trackRes.innerHTML =
            '<span class="msg msg-error">Complaint #' + esc(id) +
            ' not found.</span>';
          return;
        }
        trackRes.innerHTML = '' +
          '<div class="complaint-item" style="padding-top:0;border-bottom:none;">' +
            '<div class="ci-main">' +
              '<p class="ci-desc">' + esc(c.description) + '</p>' +
              '<p class="ci-meta">Complaint #' + esc(c.id) +
                ' &middot; Room ' + esc(c.room) +
                ' &middot; ' + esc(c.category) + '</p>' +
            '</div>' +
            pill(c.status) +
          '</div>';
      })
      .catch(function (err) {
        trackRes.innerHTML =
          '<span class="msg msg-error">' +
          esc((err && err.message) || 'Lookup failed.') + '</span>';
      });
  }

  trackBtn.addEventListener('click', doTrack);
  trackId.addEventListener('keydown', function (e) {
    if (e.key === 'Enter') { e.preventDefault(); doTrack(); }
  });

  /* ---------- logout ---------- */

  document.getElementById('logout-btn')
    .addEventListener('click', window.HostelAPI.logout);

  /* ---------- init ---------- */

  loadList();
})();
