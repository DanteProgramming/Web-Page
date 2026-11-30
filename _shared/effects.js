/* FILE: public_html/_shared/effects.js  |  SHARED EFFECTS for the Professional + Game pages (loaded as ../_shared/effects.js). Not used by the homepage. */
/* effects.js: shared effects for the Professional and Game pages.
   Loaded as ../_shared/effects.js, so it lives next to your homepage's index.html.
   Nothing here needs editing. */
(function () {
  "use strict";
  var root = document.documentElement;
  var kind = root.getAttribute("data-kind") || "pro";
  var reduce = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;

  /* ---------- sun / moon theme button (replaces the old text button) ---------- */
  var rays = "";
  for (var i = 0; i < 8; i++) {
    var a = i * Math.PI / 4;
    rays += '<line x1="' + (12 + 8.4 * Math.cos(a)).toFixed(2) + '" y1="' + (12 + 8.4 * Math.sin(a)).toFixed(2) +
            '" x2="' + (12 + 10.8 * Math.cos(a)).toFixed(2) + '" y2="' + (12 + 10.8 * Math.sin(a)).toFixed(2) + '"/>';
  }
  var ICON = '<svg viewBox="0 0 24 24" aria-hidden="true"><mask id="moon-mask"><rect width="24" height="24" fill="#fff"/>' +
    '<circle class="moon-cut" cx="12" cy="12" r="7" fill="#000"/></mask><g mask="url(#moon-mask)">' +
    '<circle class="sun-core" cx="12" cy="12" r="9" fill="currentColor"/></g>' +
    '<g class="sun-rays" stroke="currentColor" stroke-width="2" stroke-linecap="round">' + rays + '</g>' +
    '<g class="stars" fill="currentColor"><circle cx="19.5" cy="17" r="1"/><circle cx="16" cy="21" r=".7"/></g></svg>';

  var btn = document.getElementById("theme-toggle");
  if (btn) {
    var fresh = btn.cloneNode(false);          /* cloning drops any older click handlers */
    fresh.className = "fx-theme";
    fresh.removeAttribute("aria-expanded");
    fresh.innerHTML = ICON;
    btn.parentNode.replaceChild(fresh, btn);
    btn = fresh;
  }
  function saved() { try { return localStorage.getItem("theme"); } catch (e) { return null; } }
  function apply(t) {
    root.setAttribute("data-theme", t);
    if (btn) btn.setAttribute("aria-label", t === "dark" ? "Switch to light mode" : "Switch to dark mode");
  }
  apply(saved() || (window.matchMedia && window.matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light"));
  if (btn) btn.addEventListener("click", function () {
    var next = root.getAttribute("data-theme") === "dark" ? "light" : "dark";
    try { localStorage.setItem("theme", next); } catch (e) {}
    if (!document.startViewTransition || reduce) { apply(next); return; }
    var r = btn.getBoundingClientRect(), x = r.left + r.width / 2, y = r.top + r.height / 2;
    var end = Math.hypot(Math.max(x, innerWidth - x), Math.max(y, innerHeight - y));
    document.startViewTransition(function () { apply(next); }).ready.then(function () {
      root.animate({ clipPath: ["circle(0 at " + x + "px " + y + "px)", "circle(" + end + "px at " + x + "px " + y + "px)"] },
        { duration: 650, easing: "ease-in-out", pseudoElement: "::view-transition-new(root)" });
    }).catch(function () {});
  });

  /* ---------- themed background ---------- */
  var bg = document.createElement("div");
  bg.className = "fx-bg";
  bg.setAttribute("aria-hidden", "true");
  bg.innerHTML = '<span class="fx-blob a"></span><span class="fx-blob b"></span>';
  document.body.insertBefore(bg, document.body.firstChild);
  if (reduce) return;                           /* everything below is movement */

  /* ---------- particles (pixels on the Game page, sparkles on the Professional page) ---------- */
  var cv = document.createElement("canvas"), ctx = cv.getContext("2d"), dpr = Math.min(window.devicePixelRatio || 1, 2);
  cv.className = "fx-canvas"; cv.setAttribute("aria-hidden", "true"); document.body.appendChild(cv);
  var ps = [], busy = false, n = 0;
  function size() { cv.width = innerWidth * dpr; cv.height = innerHeight * dpr; ctx.setTransform(dpr, 0, 0, dpr, 0, 0); }
  size(); window.addEventListener("resize", size);
  function cols() { var cs = getComputedStyle(root); return [cs.getPropertyValue("--fx").trim(), cs.getPropertyValue("--fx2").trim()]; }
  function add(x, y, vx, vy, s, fade) { ps.push({ x: x, y: y, vx: vx, vy: vy, s: s, f: fade, life: 1, c: cols()[n++ % 2], d: Math.random() < 0.5 }); }
  function tick() {
    ctx.clearRect(0, 0, innerWidth, innerHeight);
    for (var i = ps.length - 1; i >= 0; i--) {
      var p = ps[i]; p.life -= p.f;
      if (p.life <= 0) { ps.splice(i, 1); continue; }
      p.x += p.vx; p.y += p.vy; ctx.globalAlpha = Math.min(1, p.life * 1.5); ctx.fillStyle = p.c;
      var s = kind === "game" ? p.s : p.s * p.life;
      if (kind === "game" || p.d) ctx.fillRect(p.x - s / 2, p.y - s / 2, s, s);
      else { ctx.beginPath(); ctx.arc(p.x, p.y, s / 2, 0, 6.283); ctx.fill(); }
    }
    ctx.globalAlpha = 1;
    if (ps.length) requestAnimationFrame(tick); else { busy = false; ctx.clearRect(0, 0, innerWidth, innerHeight); }
  }
  function go() { if (!busy) { busy = true; requestAnimationFrame(tick); } }
  function burst(x, y, k) {
    for (var i = 0; i < k && ps.length < 220; i++) {
      var ang = Math.random() * 6.283, v = 1 + Math.random() * 3;
      add(x, y, Math.cos(ang) * v, Math.sin(ang) * v - 1, kind === "game" ? 8 : 6 + Math.random() * 4, kind === "game" ? 0.035 : 0.025);
    }
    go();
  }

  /* ---------- cursor effects ---------- */
  var lx = -99, ly = -99;
  if (kind === "pro") {
    /* blueprint crosshair with live coordinates */
    var h = document.createElement("div"), v = document.createElement("div"), co = document.createElement("div");
    h.className = "fx-hair h"; v.className = "fx-hair v"; co.className = "fx-coord";
    [h, v, co].forEach(function (e) { document.body.appendChild(e); });
    window.addEventListener("pointermove", function (e) {
      if (e.pointerType !== "mouse") return;
      root.classList.add("fx-live");
      h.style.transform = "translateY(" + e.clientY + "px)"; v.style.transform = "translateX(" + e.clientX + "px)";
      co.style.transform = "translate(" + (e.clientX + 12) + "px," + (e.clientY + 10) + "px)";
      co.textContent = "x:" + Math.round(e.clientX) + "  y:" + Math.round(e.clientY);
    });
    document.documentElement.addEventListener("pointerleave", function () { root.classList.remove("fx-live"); });
  } else {
    /* pixel trail: square blocks snapped to an 8px grid */
    window.addEventListener("pointermove", function (e) {
      if (e.pointerType !== "mouse") return;
      var px = Math.round(e.clientX / 8) * 8, py = Math.round(e.clientY / 8) * 8;
      if (Math.abs(px - lx) + Math.abs(py - ly) < 12) return;
      lx = px; ly = py; add(px, py, 0, 0, 8, 0.04); go();
    });
  }

  /* ---------- decode effect on elements marked data-fx="decode" ---------- */
  var G = kind === "game" ? "#@%&*+=?0123456789" : "01/<>{}[]=+";
  document.querySelectorAll('[data-fx="decode"]').forEach(function (el) {
    var text = el.textContent.trim(), busy2 = false;
    el.setAttribute("aria-label", text); el.textContent = "";
    var ls = text.split("").map(function (c, i) {
      var s = document.createElement("span"); s.className = "fxch"; s.textContent = c;
      s.setAttribute("aria-hidden", "true"); s.style.setProperty("--i", i); el.appendChild(s); return s;
    });
    el.addEventListener("pointerenter", function () {
      if (busy2) return; busy2 = true; el.classList.add("fx-on");
      ls.forEach(function (s, i) {
        if (text.charAt(i) === " ") return;
        var k = 0, t = setInterval(function () {
          if (++k >= 6 + i) {
            clearInterval(t); s.textContent = text.charAt(i);
            var r = s.getBoundingClientRect(); burst(r.left + r.width / 2, r.top + r.height / 2, 4); return;
          }
          s.textContent = G.charAt(Math.floor(Math.random() * G.length));
        }, 45);
      });
      setTimeout(function () { el.classList.remove("fx-on"); busy2 = false; }, 45 * (6 + text.length) + 800);
    });
  });
})();
