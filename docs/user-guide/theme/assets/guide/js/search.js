// The guide's search. Nothing loads until the reader first focuses the box or presses "/": then the index the guide's
// hooks wrote (search/search_index.js, which sets window.__guideSearchIndex) loads as a script, since a page opened
// from disk cannot fetch a file. A result is a page: its title, its menu and what it is for. The keys are /, Up, Down,
// Enter and Esc.
//
// The ranking is `rank` below. Node loads this file for it: check_user_guide.py runs the searches of data/searches.yml.
(function () {
  "use strict";

  var MAX_RESULTS = 12;
  // Words that say nothing of what is sought, unless the search is made of them alone.
  var SMALL_WORDS = /^(a|an|and|at|by|do|for|from|how|i|in|into|is|it|my|of|on|or|the|to|with)$/;

  function wordsOf(text) {
    return String(text).toLowerCase().normalize("NFKD").replace(/[\u0300-\u036f]/g, "").split(/[^a-z0-9+]+/).filter(Boolean);
  }

  // A word without the ending that only bends it: "stars" is "star", "stacking" is "stack".
  function stemOf(word) {
    var stem = word.replace(/([^s])s$/, "$1");
    var cut = stem.replace(/(ing|ed)$/, "");
    return cut.length >= 4 ? cut : stem;
  }

  function stemsOf(text) {
    return wordsOf(text).map(stemOf);
  }

  // How well a list of words answers one: 1 when it holds it, a half when one begins with it, else 0.
  function answers(stems, term) {
    if (stems.indexOf(term) >= 0) {
      return 1;
    }
    return stems.some(function (stem) { return stem.indexOf(term) === 0; }) ? 0.5 : 0;
  }

  // The index with the words of each page taken apart, done once.
  function prepare(entries) {
    return entries.map(function (entry) {
      var counts = Object.create(null);
      stemsOf(entry.x).forEach(function (stem) {
        counts[stem] = (counts[stem] || 0) + 1;
      });
      return {
        entry: entry,
        names: [entry.t].concat(entry.a || []).map(stemsOf),
        words: (entry.k || []).map(stemsOf),
        summary: stemsOf(entry.s || ""),
        headings: stemsOf((entry.h || []).join(" ")),
        counts: counts
      };
    });
  }

  function scoreOf(page, terms) {
    var asked = terms.join(" ");
    var score = 0;
    var missing = 0;
    function phrases(lists, whole, start, all) {
      var best = 0;
      lists.forEach(function (stems) {
        var said = stems.join(" ");
        if (said === asked) {
          best = Math.max(best, whole);
        } else if ((said + " ").indexOf(asked + " ") === 0) {
          best = Math.max(best, start);
        } else if (terms.every(function (term) { return answers(stems, term) > 0; })) {
          best = Math.max(best, all);
        }
      });
      return best;
    }
    score += phrases(page.names, 120, 60, 40);
    score += phrases(page.words, 100, 40, 30);
    terms.forEach(function (term) {
      var name = Math.max.apply(null, page.names.map(function (stems) { return answers(stems, term); }));
      var word = Math.max.apply(null, [0].concat(page.words.map(function (stems) { return answers(stems, term); })));
      var count = page.counts[term] || 0;
      var here = 20 * name + 12 * word + 5 * answers(page.summary, term) + 3 * answers(page.headings, term) +
        (count ? Math.min(4, 1 + Math.log(count) / Math.LN2 / 2) : 0);
      if (!here) {
        // A word still being typed is the start of one.
        here = Object.keys(page.counts).some(function (stem) { return stem.indexOf(term) === 0; }) ? 0.5 : 0;
      }
      if (!here) {
        missing += 1;
      }
      score += here;
    });
    return missing === terms.length ? 0 : score * Math.pow(0.15, missing);
  }

  // The entries that answer a search, best first.
  function rank(pages, query) {
    var typed = wordsOf(query);
    var telling = typed.filter(function (word) { return !SMALL_WORDS.test(word); });
    var terms = (telling.length ? telling : typed).map(stemOf);
    if (!terms.length) {
      return [];
    }
    return pages.map(function (page, order) {
      return { entry: page.entry, score: scoreOf(page, terms), order: order };
    }).filter(function (found) {
      return found.score > 0;
    }).sort(function (one, other) {
      return other.score - one.score || one.order - other.order;
    }).map(function (found) {
      return found.entry;
    });
  }

  if (typeof module === "object" && module.exports) {
    module.exports = { prepare: prepare, rank: rank };
    return;
  }

  var root = document.documentElement;
  var input = document.getElementById("guide-search");
  var list = document.getElementById("guide-search-results");
  var status = document.querySelector(".search-status");
  if (!input || !list || !window.Promise) {
    return;
  }

  // What a path within the guide's site is made of. It holds no colon, so it names no scheme.
  var SITE_PATH = /^[A-Za-z0-9._~\/-]+$/;

  // An address the page states for one of the guide's own files, as a path within the site: relative to the page, or
  // from the site's root. The theme writes these addresses itself, but none is taken on trust. One with a scheme or a
  // host of its own names another place: no script is loaded from it and no result links to it. Returns null for it.
  function sitePath(stated) {
    if (typeof stated !== "string" || !SITE_PATH.test(stated) || stated.indexOf("//") === 0) {
      return null;
    }
    // A path of those characters is spelled as an address the same way; it is handed on as one.
    return encodeURI(stated);
  }

  var base = sitePath(root.getAttribute("data-base")) || ".";
  var state = { loading: null, pages: [], options: [], active: -1, timer: 0 };

  function load(stated) {
    return new Promise(function (resolve, reject) {
      var src = sitePath(stated);
      if (!src) {
        reject(new Error("The search could not load its files: the page states no address of them within the guide."));
        return;
      }
      var script = document.createElement("script");
      script.src = src;
      script.onload = resolve;
      script.onerror = function () {
        reject(new Error("The search could not load " + src));
      };
      document.head.appendChild(script);
    });
  }

  function href(location) {
    return base + (/\/$/.test(base) ? "" : "/") + location;
  }

  function announce(text) {
    if (status) {
      status.textContent = text;
    }
  }

  function setOpen(open) {
    list.hidden = !open;
    input.setAttribute("aria-expanded", open ? "true" : "false");
    if (!open) {
      input.removeAttribute("aria-activedescendant");
      state.active = -1;
    }
  }

  function note(text) {
    list.innerHTML = "";
    var paragraph = document.createElement("p");
    paragraph.className = "note";
    paragraph.textContent = text;
    list.appendChild(paragraph);
    state.options = [];
    setOpen(true);
  }

  function start() {
    if (!state.loading) {
      if (input.value.trim()) {
        note("Preparing search…");
      }
      state.loading = (window.__guideSearchIndex ? Promise.resolve() : load(root.getAttribute("data-search-index")))
        .then(function () {
          state.pages = prepare(window.__guideSearchIndex.entries);
        });
      state.loading.catch(function (error) {
        note(error.message);
      });
    }
    return state.loading;
  }

  function part(tag, name, text) {
    var made = document.createElement(tag);
    if (name) {
      made.className = name;
    }
    made.textContent = text;
    return made;
  }

  function render(query) {
    list.innerHTML = "";
    state.options = [];
    state.active = -1;
    if (!query.trim()) {
      setOpen(false);
      return;
    }
    var found = rank(state.pages, query).slice(0, MAX_RESULTS);
    if (!found.length) {
      note("Nothing in the guide matches “" + query.trim() + "”.");
      announce("No results");
      return;
    }
    found.forEach(function (entry) {
      var option = document.createElement("a");
      option.setAttribute("role", "option");
      option.setAttribute("aria-selected", "false");
      option.id = "guide-search-option-" + state.options.length;
      option.href = href(entry.l);
      option.appendChild(part("b", "", entry.t));
      if (entry.m) {
        option.appendChild(part("span", "where", entry.m));
      }
      if (entry.s) {
        option.appendChild(part("span", "what", entry.s));
      }
      list.appendChild(option);
      state.options.push(option);
    });
    setOpen(true);
    announce(found.length + (found.length === 1 ? " result" : " results"));
  }

  function search() {
    var query = input.value;
    start().then(function () {
      if (input.value === query) {
        render(query);
      }
    });
  }

  function activate(position) {
    if (!state.options.length) {
      return;
    }
    if (state.active >= 0) {
      state.options[state.active].setAttribute("aria-selected", "false");
    }
    state.active = (position + state.options.length) % state.options.length;
    var option = state.options[state.active];
    option.setAttribute("aria-selected", "true");
    input.setAttribute("aria-activedescendant", option.id);
    if (option.scrollIntoView) {
      option.scrollIntoView({ block: "nearest" });
    }
  }

  input.addEventListener("focus", function () {
    start();
    if (input.value.trim() && state.options.length) {
      setOpen(true);
    }
  });

  input.addEventListener("input", function () {
    window.clearTimeout(state.timer);
    state.timer = window.setTimeout(search, 60);
  });

  input.addEventListener("keydown", function (event) {
    if (event.key === "ArrowDown") {
      event.preventDefault();
      activate(state.active + 1);
    } else if (event.key === "ArrowUp") {
      event.preventDefault();
      activate(state.active - 1);
    } else if (event.key === "Enter") {
      var option = state.options[state.active >= 0 ? state.active : 0];
      if (option) {
        event.preventDefault();
        window.location.href = option.href;
      }
    } else if (event.key === "Escape") {
      if (!list.hidden) {
        setOpen(false);
      } else {
        input.blur();
      }
    }
  });

  document.addEventListener("keydown", function (event) {
    if (event.key !== "/" || event.ctrlKey || event.metaKey || event.altKey) {
      return;
    }
    var target = event.target;
    var editing = target && (target.isContentEditable || /^(input|textarea|select)$/i.test(target.tagName));
    if (!editing) {
      event.preventDefault();
      input.focus();
    }
  });

  document.addEventListener("click", function (event) {
    if (!list.hidden && !event.target.closest(".search")) {
      setOpen(false);
    }
  });
})();
