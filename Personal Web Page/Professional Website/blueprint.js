/* FILE: Professional Website/blueprint.js | About me page: scroll reveal. Loads after script.js and only adds to it. */
/* 5. Blueprint reveal: cards, skills, photos and headings fade in as you scroll */
if ('IntersectionObserver' in window && !(window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches)) {
  document.documentElement.classList.add('js-rv');
  var rv = new IntersectionObserver(function (entries) {
    entries.forEach(function (e) { if (e.isIntersecting) { e.target.classList.add('in'); rv.unobserve(e.target); } });
  }, { threshold: 0.12 });
  document.querySelectorAll('.card, .skills > div, .gallery .photo, .section h2').forEach(function (el) { rv.observe(el); });
}
