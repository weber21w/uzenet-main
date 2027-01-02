(function () {
	"use strict";

	let manifest = null;
	let flatPages = [];
	const mdCache = new Map();
	let activePage = null;
	let activeMd = "";

	const MD_TO_SLUG = {
		"FIRST_SETUP.md": "untool",
		"BOOTLOADER6.md": "bootloader6",
		"CUSTOM_LOADING.md": "bl6-custom-loading",
		"COPROC_OVERVIEW.md": "coproc-overview",
		"COPROC_GRAPHICS.md": "coproc-graphics",
		"COPROC_COMPUTE.md": "coproc-compute",
		"COPROC_AUDIO.md": "coproc-audio",
		"BRRX_AUDIO.md": "brrx-audio",
		"COPROC_VM.md": "coproc-vm",
		"COPROC_CPUS.md": "coproc-cpus",
		"COPROC_SYSTEM.md": "coproc-system",
		"OS_RUNTIME.md": "os-runtime",
		"PROTOCOL_V4.md": "protocol"
	};

	function esc(s) {
		return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
	}

	function slugify(s) {
		return s.toLowerCase().replace(/`[^`]*`/g, m => m.slice(1, -1))
			.replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "") || "sec";
	}

	function resolveLink(href, page) {
		if (!href) return "#";
		if (/^https?:\/\//i.test(href) || href.startsWith("/")) return href;
		if (href.startsWith("#")) {
			/* "#slug" and "#slug/section" name a wiki page; any other hash is a heading on this page. */
			const target = href.slice(1);
			if (!page || flatPages.some(p => p.slug === target.split("/")[0])) return href;
			return "#" + page.slug + "/" + target;
		}
		const [pathPart, hashPart] = href.split("#");
		const base = pathPart.split("/").pop();
		if (MD_TO_SLUG[base]) {
			return "#" + MD_TO_SLUG[base] + (hashPart ? "/" + hashPart : "");
		}
		const baseDir = (page && page.baseDir) || "";
		const parts = (baseDir + pathPart).split("/");
		const norm = [];
		for (const p of parts) {
			if (!p || p === ".") continue;
			if (p === "..") norm.pop();
			else norm.push(p);
		}
		return manifest.repo + "/" + norm.join("/") + (hashPart ? "#" + hashPart : "");
	}

	/* Relative image paths are relative to the page's own .md file. */
	function resolveImage(src, page) {
		if (/^https?:\/\//i.test(src) || src.startsWith("/")) return src;
		return "/wiki/" + page.file.replace(/[^/]*$/, "") + src;
	}

	function renderInline(text, page) {
		const codeTokens = [];
		let s = text.replace(/`([^`]+)`/g, (_, code) => {
			codeTokens.push("<code>" + esc(code) + "</code>");
			return "\x00C" + (codeTokens.length - 1) + "\x00";
		});
		s = esc(s);
		s = s.replace(/!\[([^\]]*)\]\(([^)\s]+)\)/g, (_, alt, src) => {
			codeTokens.push('<a class="wikiImg" href="' + resolveImage(src, page) + '" target="_blank" rel="noopener">' +
				'<img src="' + resolveImage(src, page) + '" alt="' + alt + '" loading="lazy" /></a>');
			return "\x00C" + (codeTokens.length - 1) + "\x00";
		});
		s = s.replace(/\[([^\]]+)\]\(([^)]+)\)/g, (_, label, href) => {
			const url = resolveLink(href.trim(), page);
			const ext = /^https?:\/\//i.test(url) ? ' target="_blank" rel="noopener"' : "";
			return '<a href="' + esc(url) + '"' + ext + ">" + label + "</a>";
		});
		s = s.replace(/\*\*([^*]+)\*\*/g, "<strong>$1</strong>");
		s = s.replace(/(^|[^\*])\*([^*]+)\*/g, "$1<em>$2</em>");
		s = s.replace(/\x00C(\d+)\x00/g, (_, idx) => codeTokens[Number(idx)]);
		return s;
	}

	function splitTableRow(line) {
		const trimmed = line.trim().replace(/^\|/, "").replace(/\|$/, "");
		const cells = [];
		let cur = "", inCode = false;
		for (let i = 0; i < trimmed.length; i++) {
			const ch = trimmed[i];
			if (ch === "`") inCode = !inCode;
			if (ch === "\\" && trimmed[i + 1] === "|") { cur += "|"; i++; continue; }
			if (ch === "|" && !inCode) { cells.push(cur.trim()); cur = ""; continue; }
			cur += ch;
		}
		cells.push(cur.trim());
		return cells;
	}

	function renderMarkdown(md, page) {
		const lines = md.replace(/\r\n/g, "\n").split("\n");
		const out = [];
		const toc = [];
		let i = 0;

		while (i < lines.length) {
			const line = lines[i];

			if (/^\s*```/.test(line)) {
				const lang = line.trim().slice(3).trim();
				const codeLines = [];
				i++;
				while (i < lines.length && !/^\s*```/.test(lines[i])) {
					codeLines.push(lines[i]);
					i++;
				}
				i++;
				const codeText = codeLines.join("\n");
				out.push('<pre data-lang="' + esc(lang) + '"><button type="button" class="wikiCopyCode">Copy</button><code>' + esc(codeText) + "</code></pre>");
				continue;
			}

			if (/^\s*---+\s*$/.test(line)) {
				out.push("<hr />");
				i++;
				continue;
			}

			const hm = line.match(/^(#{1,4})\s+(.*)$/);
			if (hm) {
				const lvl = hm[1].length;
				const rawTitle = hm[2].trim();
				const id = slugify(rawTitle);
				if (lvl === 2 || lvl === 3) toc.push({ lvl, id, text: rawTitle.replace(/`/g, "").replace(/\*\*/g, "") });
				out.push("<h" + lvl + ' id="' + id + '">' + renderInline(rawTitle, page) + "</h" + lvl + ">");
				i++;
				continue;
			}

			if (/^\s*>/.test(line)) {
				const bq = [];
				while (i < lines.length && /^\s*>/.test(lines[i])) {
					bq.push(lines[i].replace(/^\s*>\s?/, ""));
					i++;
				}
				const alertM = bq[0] && bq[0].match(/^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]$/i);
				if (alertM) {
					const kind = alertM[1].toLowerCase();
					const body = bq.slice(1).join(" ");
					out.push('<div class="wikiCallout ' + kind + '"><div class="wikiCalloutTitle">' + esc(alertM[1]) + "</div><p>" + renderInline(body, page) + "</p></div>");
				} else {
					out.push('<div class="wikiCallout"><p>' + renderInline(bq.join(" "), page) + "</p></div>");
				}
				continue;
			}

			if (line.includes("|") && i + 1 < lines.length && /^\s*\|?\s*:?-{3,}:?\s*(\|\s*:?-{3,}:?\s*)+\|?\s*$/.test(lines[i + 1])) {
				const headers = splitTableRow(line);
				i += 2;
				const rows = [];
				while (i < lines.length && lines[i].includes("|") && lines[i].trim() !== "") {
					rows.push(splitTableRow(lines[i]));
					i++;
				}
				let tbl = '<div class="wikiTableWrap"><table><thead><tr>';
				for (const h of headers) tbl += "<th>" + renderInline(h, page) + "</th>";
				tbl += "</tr></thead><tbody>";
				for (const r of rows) {
					tbl += "<tr>";
					for (let c = 0; c < headers.length; c++) tbl += "<td>" + renderInline(r[c] || "", page) + "</td>";
					tbl += "</tr>";
				}
				tbl += "</tbody></table></div>";
				out.push(tbl);
				continue;
			}

			if (/^\s*[-*]\s+/.test(line) || /^\s*\d+\.\s+/.test(line)) {
				const isOrd = /^\s*\d+\.\s+/.test(line);
				const tag = isOrd ? "ol" : "ul";
				const items = [];
				while (i < lines.length && (isOrd ? /^\s*\d+\.\s+/.test(lines[i]) : /^\s*[-*]\s+/.test(lines[i]))) {
					items.push("<li>" + renderInline(lines[i].replace(/^\s*(?:[-*]|\d+\.)\s+/, ""), page) + "</li>");
					i++;
				}
				out.push("<" + tag + ">" + items.join("") + "</" + tag + ">");
				continue;
			}

			if (line.trim() === "") { i++; continue; }

			const para = [];
			while (i < lines.length && lines[i].trim() !== "" &&
				!/^\s*(```|#{1,4}\s|>|---+\s*$|[-*]\s+|\d+\.\s+)/.test(lines[i]) &&
				!(lines[i].includes("|") && i + 1 < lines.length && /^\s*\|?\s*:?-{3,}:?/.test(lines[i + 1]))) {
				para.push(lines[i].trim());
				i++;
			}
			out.push("<p>" + renderInline(para.join(" "), page) + "</p>");
		}

		return { html: out.join("\n"), toc };
	}

	/* Convert Markdown -> clean uzebox.org/wiki MediaWiki markup */
	function markdownToMediaWiki(md, page) {
		const lines = md.replace(/\r\n/g, "\n").split("\n");
		const out = [];
		let i = 0;

		function mwInline(text) {
			const codeTokens = [];
			let s = text.replace(/`([^`]+)`/g, (_, code) => {
				codeTokens.push("<code>" + code.replace(/</g, "&lt;").replace(/>/g, "&gt;") + "</code>");
				return "\x00C" + (codeTokens.length - 1) + "\x00";
			});
			/* uzebox.org needs each image uploaded under the same file name. */
			s = s.replace(/!\[([^\]]*)\]\(([^)\s]+)\)/g, (_, alt, src) =>
				"[[File:" + src.split("/").pop() + "|frameless|640px|" + alt.replace(/\|/g, "-") + "]]");
			s = s.replace(/\[([^\]]+)\]\(([^)]+)\)/g, (_, label, href) => {
				let url = resolveLink(href.trim(), page);
				if (url.startsWith("#")) url = "https://uzenet.us/wiki/" + url;
				return "[" + url + " " + label + "]";
			});
			s = s.replace(/\*\*([^*]+)\*\*/g, "'''$1'''");
			s = s.replace(/(^|[^\*])\*([^*]+)\*/g, "$1''$2''");
			s = s.replace(/\x00C(\d+)\x00/g, (_, idx) => codeTokens[Number(idx)]);
			return s;
		}

		while (i < lines.length) {
			const line = lines[i];
			if (/^\s*```/.test(line)) {
				out.push("<pre>");
				i++;
				while (i < lines.length && !/^\s*```/.test(lines[i])) {
					out.push(lines[i]);
					i++;
				}
				i++;
				out.push("</pre>");
				continue;
			}
			if (/^\s*---+\s*$/.test(line)) { i++; continue; }
			const hm = line.match(/^(#{1,4})\s+(.*)$/);
			if (hm) {
				const lvl = hm[1].length;
				if (lvl === 1) { i++; continue; } /* MediaWiki uses page title as H1 */
				const eq = "=".repeat(lvl);
				out.push(eq + " " + mwInline(hm[2].trim()) + " " + eq);
				i++;
				continue;
			}
			if (/^\s*>/.test(line)) {
				const bq = [];
				while (i < lines.length && /^\s*>/.test(lines[i])) {
					const t = lines[i].replace(/^\s*>\s?/, "");
					if (!/^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]$/i.test(t)) bq.push(t);
					i++;
				}
				out.push("'''Note:''' " + mwInline(bq.join(" ")));
				continue;
			}
			if (line.includes("|") && i + 1 < lines.length && /^\s*\|?\s*:?-{3,}:?\s*(\|\s*:?-{3,}:?\s*)+\|?\s*$/.test(lines[i + 1])) {
				const headers = splitTableRow(line);
				i += 2;
				out.push('{| class="wikitable"');
				out.push("! " + headers.map(mwInline).join(" !! "));
				while (i < lines.length && lines[i].includes("|") && lines[i].trim() !== "") {
					const cells = splitTableRow(lines[i]);
					out.push("|-");
					out.push("| " + headers.map((_, idx) => mwInline(cells[idx] || "")).join(" || "));
					i++;
				}
				out.push("|}");
				continue;
			}
			const ul = line.match(/^(\s*)[-*]\s+(.*)$/);
			if (ul) {
				const depth = Math.floor(ul[1].length / 2) + 1;
				out.push("*".repeat(depth) + " " + mwInline(ul[2]));
				i++;
				continue;
			}
			const ol = line.match(/^(\s*)\d+\.\s+(.*)$/);
			if (ol) {
				const depth = Math.floor(ol[1].length / 2) + 1;
				out.push("#".repeat(depth) + " " + mwInline(ol[2]));
				i++;
				continue;
			}
			out.push(line.trim() ? mwInline(line) : "");
			i++;
		}
		out.push("", "[[Category:Uzenet]]");
		return out.join("\n").replace(/\n{3,}/g, "\n\n").trim() + "\n";
	}

	async function fetchMd(page) {
		if (mdCache.has(page.slug)) return mdCache.get(page.slug);
		const res = await fetch("/wiki/" + page.file + "?v=20261231-1");
		if (!res.ok) throw new Error("Failed to load " + page.file);
		const txt = await res.text();
		mdCache.set(page.slug, txt);
		return txt;
	}

	function renderSidebar() {
		const nav = document.getElementById("wikiNav");
		nav.innerHTML = "";
		for (const sec of manifest.sections) {
			const h = document.createElement("div");
			h.className = "wikiSecTitle";
			h.textContent = sec.title;
			nav.appendChild(h);
			for (const p of sec.pages) {
				const a = document.createElement("a");
				a.href = "#" + p.slug;
				a.dataset.slug = p.slug;
				a.textContent = p.title;
				a.addEventListener("click", () => {
					document.getElementById("wikiSidebar").classList.remove("open");
				});
				nav.appendChild(a);
			}
		}
	}

	function renderPager(slug) {
		const idx = flatPages.findIndex(p => p.slug === slug);
		const pager = document.getElementById("wikiPager");
		pager.innerHTML = "";
		const prev = idx > 0 ? flatPages[idx - 1] : null;
		const next = idx >= 0 && idx + 1 < flatPages.length ? flatPages[idx + 1] : null;
		if (prev) {
			const a = document.createElement("a");
			a.href = "#" + prev.slug;
			a.textContent = "← " + prev.title;
			pager.appendChild(a);
		} else {
			pager.appendChild(document.createElement("span"));
		}
		if (next) {
			const a = document.createElement("a");
			a.href = "#" + next.slug;
			a.textContent = next.title + " →";
			pager.appendChild(a);
		}
	}

	async function loadPage(rawHash) {
		const cleaned = (rawHash || "#home").replace(/^#/, "");
		const [slugPart, anchorPart] = cleaned.split("/");
		const page = flatPages.find(p => p.slug === slugPart) || flatPages[0];
		activePage = page;

		for (const a of document.querySelectorAll("#wikiNav a")) {
			a.classList.toggle("active", a.dataset.slug === page.slug);
		}
		document.getElementById("wikiBreadcrumb").textContent = "UzeNet Wiki / " + page.section + " / " + page.title;
		document.getElementById("btnViewGitHub").href = manifest.repo + "/" + page.github;
		document.title = page.title + " — UzeNet Wiki";

		try {
			const md = await fetchMd(page);
			activeMd = md;
			const { html, toc } = renderMarkdown(md, page);
			const art = document.getElementById("wikiArticle");
			art.innerHTML = html;

			for (const btn of art.querySelectorAll(".wikiCopyCode")) {
				btn.addEventListener("click", async () => {
					const code = btn.nextElementSibling ? btn.nextElementSibling.textContent : "";
					try {
						await navigator.clipboard.writeText(code);
						btn.textContent = "Copied!";
						setTimeout(() => { btn.textContent = "Copy"; }, 1400);
					} catch (_) {}
				});
			}

			const tocEl = document.getElementById("wikiToc");
			tocEl.innerHTML = "";
			for (const item of toc) {
				const a = document.createElement("a");
				a.href = "#" + page.slug + "/" + item.id;
				a.className = "h" + item.lvl;
				a.textContent = item.text;
				tocEl.appendChild(a);
			}
			renderPager(page.slug);

			if (anchorPart) {
				const target = document.getElementById(anchorPart);
				if (target) target.scrollIntoView({ behavior: "smooth" });
			} else {
				window.scrollTo({ top: 0 });
			}
		} catch (err) {
			document.getElementById("wikiArticle").innerHTML = "<p>Error loading page: " + esc(String(err)) + "</p>";
		}
	}

	async function runSearch(query) {
		const box = document.getElementById("wikiSearchResults");
		const q = query.trim().toLowerCase();
		if (q.length < 2) { box.classList.add("hidden"); box.innerHTML = ""; return; }
		await Promise.all(flatPages.map(p => fetchMd(p).catch(() => "")));
		const hits = [];
		for (const p of flatPages) {
			const txt = mdCache.get(p.slug) || "";
			const hay = (p.title + "\n" + txt).toLowerCase();
			const pos = hay.indexOf(q);
			if (pos !== -1) {
				const rawIdx = txt.toLowerCase().indexOf(q);
				let snip = p.section;
				if (rawIdx !== -1) {
					const start = Math.max(0, rawIdx - 32);
					snip = txt.slice(start, start + 92).replace(/\s+/g, " ").replace(/[#`*]/g, "");
				}
				hits.push({ page: p, score: p.title.toLowerCase().includes(q) ? 0 : 1, snip });
			}
		}
		hits.sort((a, b) => a.score - b.score);
		if (!hits.length) {
			box.innerHTML = '<div class="wikiSearchHit"><div class="wikiSearchHitSnip">No matching pages.</div></div>';
		} else {
			box.innerHTML = hits.slice(0, 8).map(h =>
				'<a class="wikiSearchHit" href="#' + h.page.slug + '"><div class="wikiSearchHitTitle">' +
				esc(h.page.title) + '</div><div class="wikiSearchHitSnip">' + esc(h.snip) + "</div></a>"
			).join("");
		}
		box.classList.remove("hidden");
	}

	async function init() {
		const res = await fetch("/wiki/manifest.json?v=20261231-1");
		manifest = await res.json();
		flatPages = [];
		for (const sec of manifest.sections) {
			for (const p of sec.pages) {
				p.section = sec.title;
				flatPages.push(p);
			}
		}
		renderSidebar();

		document.getElementById("wikiMenuBtn").addEventListener("click", () => {
			document.getElementById("wikiSidebar").classList.toggle("open");
		});
		const searchEl = document.getElementById("wikiSearch");
		searchEl.addEventListener("input", () => runSearch(searchEl.value));
		document.getElementById("wikiSearchResults").addEventListener("click", () => {
			document.getElementById("wikiSearchResults").classList.add("hidden");
			searchEl.value = "";
			document.getElementById("wikiSidebar").classList.remove("open");
		});

		const btnCopy = document.getElementById("btnCopyMediaWiki");
		btnCopy.addEventListener("click", async () => {
			if (!activePage) return;
			const mw = markdownToMediaWiki(activeMd, activePage);
			try {
				await navigator.clipboard.writeText(mw);
				btnCopy.textContent = "Copied MediaWiki!";
				setTimeout(() => { btnCopy.textContent = "Copy MediaWiki"; }, 1800);
			} catch (_) {
				window.prompt("Copy MediaWiki markup:", mw);
			}
		});

		document.getElementById("btnDownloadWiki").addEventListener("click", () => {
			if (!activePage) return;
			const mw = markdownToMediaWiki(activeMd, activePage);
			const blob = new Blob([mw], { type: "text/plain;charset=utf-8" });
			const a = document.createElement("a");
			a.href = URL.createObjectURL(blob);
			a.download = activePage.slug + ".wiki";
			a.click();
			setTimeout(() => URL.revokeObjectURL(a.href), 1000);
		});

		window.addEventListener("hashchange", () => loadPage(location.hash));
		await loadPage(location.hash);
	}

	init();
})();
