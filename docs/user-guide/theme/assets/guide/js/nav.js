// The menu: open at the reader's page wherever that is in it, and the drawer the header's button opens in a narrow
// window.
(function () {
  "use strict";

  var root = document.documentElement;
  var button = document.querySelector(".menu-btn");
  var menu = document.getElementById("guide-drawer");
  if (!menu) {
    return;
  }

  // The menu scrolls by itself: the reader's page is brought to its middle when it lies outside of what shows.
  function showCurrent() {
    var current = menu.querySelector("[aria-current]");
    if (!current) {
      return;
    }
    var frame = menu.getBoundingClientRect();
    var place = current.getBoundingClientRect();
    if (place.top < frame.top || place.bottom > frame.bottom) {
      menu.scrollTop += place.top - frame.top - (frame.height - place.height) / 2;
    }
  }

  function setOpen(open) {
    root.classList.toggle("nav-open", open);
    button.setAttribute("aria-expanded", open ? "true" : "false");
    button.setAttribute("aria-label", open ? "Close the menu" : "Open the menu");
    if (open) {
      showCurrent();
      menu.querySelector("[aria-current], summary").focus({ preventScroll: true });
    }
  }

  showCurrent();
  if (!button) {
    return;
  }
  button.addEventListener("click", function () {
    setOpen(!root.classList.contains("nav-open"));
  });
  document.querySelector(".drawer-backdrop").addEventListener("click", function () {
    setOpen(false);
  });
  document.addEventListener("keydown", function (event) {
    if (event.key === "Escape" && root.classList.contains("nav-open")) {
      setOpen(false);
      button.focus();
    }
  });
  menu.addEventListener("click", function (event) {
    if (event.target.closest("a")) {
      setOpen(false);
    }
  });
})();
