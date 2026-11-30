/* FILE: Game/arcade.js | Games page: arcade score + PRESS START labels. Loads after script.js and only adds to it. */
(function () {
  "use strict";
  document.querySelectorAll(".card-go").forEach(function (el) {
    var t = el.textContent;
    if (/^Play/i.test(t)) el.textContent = /new tab/i.test(t) ? "\u25B6 PRESS START (new tab)" : "\u25B6 PRESS START";
    else if (/not playable/i.test(t)) el.textContent = "NOT PLAYABLE ONLINE";
  });
})();

/* ---------- Arcade score: hover a game +100, click one +500. Your best score is remembered. ---------- */
(function () {
  "use strict";
  var scoreEl = document.getElementById("score"), hiEl = document.getElementById("hi"), list = document.getElementById("games");
  if (!scoreEl || !list) return;
  var score = 0, hi = 9999;
  try { hi = Math.max(9999, parseInt(localStorage.getItem("game-hi"), 10) || 0); } catch (e) {}
  function show() {
    scoreEl.textContent = String(score).padStart(6, "0");
    hiEl.textContent = String(hi).padStart(6, "0");
  }
  function add(n) {
    score += n;
    if (score > hi) { hi = score; try { localStorage.setItem("game-hi", hi); } catch (e) {} }
    show();
  }
  show();
  list.addEventListener("mouseover", function (e) {
    var c = e.target.closest(".card");
    if (c && !c.contains(e.relatedTarget)) add(100);
  });
  list.addEventListener("click", function (e) { if (e.target.closest(".card")) add(500); });
})();
