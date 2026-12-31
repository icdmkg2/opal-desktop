const { invoke } = window.__TAURI__.core;
const $ = id => document.getElementById(id);
const mobile = matchMedia("(max-width: 720px)");
const icons = {
  sun: "M16 12a4 4 0 1 1-8 0 4 4 0 1 1 8 0 M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1 1m12 12 1 1M5 19l1-1M18 6l1-1",
  refresh: "M20 10a8 8 0 1 0-1 6M20 4v6h-6",
  search: "M17 10.5a6.5 6.5 0 1 1-13 0 6.5 6.5 0 1 1 13 0M15 15l6 6",
  back: "M15 5l-7 7 7 7",
  smile: "M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0M9 10h.1M15 10h.1M8.5 14q3.5 5 7 0",
  send: "M12 20V4m-7 7 7-7 7 7",
};
for (const el of document.querySelectorAll("[data-icon]")) {
  el.innerHTML = '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="' + icons[el.dataset.icon] + '"/></svg>';
  if (el.title) el.setAttribute("aria-label", el.title);
}
document.body.classList.toggle("light", localStorage.theme === "light");
$("theme").onclick = () => {
  localStorage.theme = document.body.classList.toggle("light") ? "light" : "dark";
};

function node(tag, cls, text = "") {
  const el = document.createElement(tag);
  el.className = cls;
  el.textContent = text;
  return el;
}
function action(text, run) {
  const el = node("button", "pill", text);
  el.onclick = run;
  return el;
}
function avatar(chat) {
  const initials = chat.title.trim().split(/\s+/).slice(0, 2).map(w => Array.from(w)[0]).join("");
  const el = node("span", "avatar", initials.toUpperCase());
  el.style.setProperty("--h", [...chat.id].reduce((n, c) => (n * 31 + c.charCodeAt(0)) % 360, 0));
  return el;
}

let stage, chats = [], limit = 100, unread = false, current, refreshing = false;
const drafts = new Map();
const sending = new Set();
const steps = {
  phone: ["Sign in to Telegram", "Enter your phone number with country code.", "tel", "+1 555 123 4567"],
  code: ["Check Telegram", "Enter the login code Telegram sent you.", "text", "Login code"],
  password: ["Two-step verification", "Enter your Telegram password.", "password", "Password"],
  configuration: ["Configuration required", "Set TG_ID and TG_HASH and restart Opal."],
  retry: ["Couldn’t open Telegram", "Check your connection and retry."],
};
function showAuth(state) {
  stage = state.stage;
  if (state.authorized) {
    $("credential").value = "";
    $("login").hidden = true;
    $("inbox").hidden = false;
    $("account").textContent = state.user_name || "Telegram";
    refresh();
    return;
  }
  const [title, copy, type, placeholder] = steps[stage];
  $("heading").textContent = title;
  $("copy").textContent = copy;
  $("auth").hidden = stage === "configuration";
  $("back").hidden = !["code", "password"].includes(stage);
  Object.assign($("credential"), { value: "", type: type || "text", hidden: !type,
    required: !!type, placeholder: placeholder || "", autocomplete: stage === "code" ? "one-time-code" : "off" });
  $("credential").focus();
}
$("back").onclick = () => {
  $("error").textContent = "";
  showAuth({ stage: "phone" });
};
$("auth").onsubmit = async event => {
  event.preventDefault();
  const input = $("credential").value;
  const button = $("auth").querySelector("button");
  if (button.disabled) return;
  button.disabled = $("back").disabled = true;
  $("error").textContent = "";
  try {
    if (stage === "phone") {
      await invoke("request_login_code", { phone: input.trim() });
      showAuth({ stage: "code" });
    } else if (stage === "code") {
      showAuth(await invoke("submit_login_code", { code: input.trim() }));
    } else if (stage === "password") {
      showAuth(await invoke("submit_password", { password: input }));
    } else {
      showAuth(await invoke("auth_state"));
    }
  } catch (error) {
    $("error").textContent = String(error);
  } finally {
    button.disabled = $("back").disabled = false;
  }
};

const date = stamp => new Date(stamp * 1000);
const time = stamp => date(stamp).toLocaleTimeString([], {hour:"2-digit", minute:"2-digit"});
const day = stamp => date(stamp).toDateString() === new Date().toDateString() ? "Today"
  : date(stamp).toLocaleDateString([], {month:"short", day:"numeric", year:"numeric"});
function renderChats() {
  const query = $("query").value.trim().toLowerCase();
  const list = document.createDocumentFragment();
  for (const c of chats) {
    if ((unread && !c.unread) || !(c.title + " " + c.subtitle).toLowerCase().includes(query)) continue;
    const row = node("button", "row");
    row.setAttribute("aria-current", String(current?.id === c.id));
    row.onclick = () => openChat(c);
    const info = node("div", "grow");
    info.append(node("strong", "", c.title), node("small", "", c.preview || c.subtitle));
    const meta = node("div", "meta");
    if (c.updated_at) meta.append(node("time", "", day(c.updated_at) === "Today" ? time(c.updated_at)
      : date(c.updated_at).toLocaleDateString([], {month:"short", day:"numeric"})));
    if (c.unread) meta.append(node("b", "", c.unread));
    row.append(avatar(c), info, meta);
    list.append(row);
  }
  if (!list.childElementCount) list.append(node("p", "hint", query ? "No matching chats" : unread ? "No unread chats" : "No chats yet"));
  if (chats.length === limit && limit < 1000) list.append(action("Load more chats", () => refresh(limit + 100)));
  $("chats").replaceChildren(list);
}
$("query").oninput = renderChats;
for (const id of ["all", "unread"]) $(id).onclick = () => {
  unread = id === "unread";
  for (const key of ["all", "unread"]) $(key).setAttribute("aria-pressed", String(key === id));
  renderChats();
};
async function refresh(count = limit) {
  if (refreshing) return;
  refreshing = $("refresh").disabled = true;
  $("sync").textContent = "Updating…";
  if (!chats.length) $("chats").replaceChildren(node("p", "hint", "Loading chats…"));
  try {
    chats = await invoke("list_chats", {limit:count});
    limit = count;
    $("sync").textContent = "Updated " + time(Date.now() / 1000);
    if (!current && chats.length && !mobile.matches) openChat(chats[0]);
    else renderChats();
  } catch (err) {
    $("sync").replaceChildren(action("Retry sync", () => refresh(count)));
    const error = node("p", "hint", String(err));
    renderChats();
    $("chats").prepend(error);
  } finally {
    refreshing = $("refresh").disabled = false;
  }
}
$("refresh").onclick = () => { refresh(); load(); };
function notice(reason = "", retry) {
  $("notice").hidden = !reason;
  $("reason").textContent = reason;
  $("retry").hidden = !retry;
  $("retry").onclick = retry || null;
}
function openChat(chat) {
  current = {id:chat.id, title:chat.title, items:[], more:false};
  $("inbox").classList.add("opened");
  $("top").hidden = false;
  $("picture").replaceChildren(avatar(chat));
  $("name").textContent = chat.title;
  $("subtitle").textContent = chat.subtitle;
  $("composer").hidden = chat.broadcast;
  $("emoji").hidden = $("filter").hidden = true;
  $("filter").value = "";
  $("draft").value = drafts.get(chat.id) || "";
  resize();
  notice();
  renderChats();
  $("feed").replaceChildren(node("span", "pill", "Loading messages…"));
  load();
}
$("close").onclick = () => {
  $("inbox").classList.remove("opened");
  current = null;
  renderChats();
};
mobile.onchange = () => {
  if (!mobile.matches && !current && chats.length) openChat(chats[0]);
};
const historyPane = $("history");
historyPane.onscroll = () => {
  $("latest").hidden = historyPane.scrollHeight - historyPane.scrollTop - historyPane.clientHeight < 150;
};
$("latest").onclick = () => historyPane.scrollTop = historyPane.scrollHeight;
function renderFeed(bottom = false) {
  const query = $("filter").value.toLowerCase();
  const list = document.createDocumentFragment();
  if (current.more) list.append(action("Older messages", () => load(true)));
  let prev;
  for (const m of current.items) {
    if (!m.text.toLowerCase().includes(query)) continue;
    const label = day(m.timestamp);
    if (label !== prev) list.append(node("span", "pill", label));
    prev = label;
    const bubble = node("article", m.outgoing ? "out" : "in");
    if (!m.outgoing && m.sender && m.sender !== current.title) bubble.append(node("strong", "", m.sender));
    const content = node("span", "", m.text);
    content.dir = "auto";
    bubble.append(content, node("time", "", time(m.timestamp)));
    list.append(bubble);
  }
  if (!prev) list.append(node("span", "pill", query ? "No matches" : "No messages yet"));
  $("feed").replaceChildren(list);
  if (bottom) historyPane.scrollTop = historyPane.scrollHeight;
  historyPane.onscroll();
}
async function load(older = false) {
  const chat = current;
  if (!chat || chat.loading) return;
  chat.loading = true;
  const newest = chat.items.at(-1)?.id ?? 0;
  try {
    const page = await invoke("list_messages", {chatId:chat.id, before:older ? chat.items[0].id : null});
    if (current !== chat) return;
    const height = historyPane.scrollHeight;
    const bottom = !older && (!chat.items.length || height - historyPane.scrollTop - historyPane.clientHeight < 65);
    const items = older ? page.concat(chat.items) : [
      ...chat.items.filter(m => page.length === 50 && m.id < page[0].id && m.id <= newest),
      ...page,
      ...chat.items.filter(m => m.id > Math.max(newest, page.at(-1)?.id ?? 0)),
    ];
    if (!chat.loaded || older || page.length < 50) chat.more = page.length === 50;
    if (chat.failed) notice();
    chat.failed = false;
    if (chat.loaded && !older && JSON.stringify(items) === JSON.stringify(chat.items)) return;
    chat.items = items;
    chat.loaded = true;
    renderFeed(bottom);
    if (older) historyPane.scrollTop += historyPane.scrollHeight - height;
  } catch (err) {
    if (chat !== current) return;
    if (!chat.loaded) $("feed").replaceChildren();
    chat.failed = true;
    notice(String(err), () => load(older));
  } finally {
    chat.loading = false;
  }
}
$("filter").oninput = () => renderFeed(true);
$("find").onclick = () => {
  $("filter").hidden = !$("filter").hidden;
  $("filter").value = "";
  if (!$("filter").hidden) $("filter").focus();
  renderFeed(true);
};

function resize() {
  const draft = $("draft");
  draft.style.height = "auto";
  draft.style.height = draft.scrollHeight + "px";
  drafts.set(current.id, draft.value);
  $("send").disabled = !draft.value.trim() || sending.has(current.id);
}
$("draft").oninput = resize;
$("draft").onkeydown = event => {
  if (event.key === "Enter" && !event.shiftKey && !event.isComposing) {
    event.preventDefault();
    $("composer").requestSubmit();
  }
};
for (const emoji of "😀 😂 🥹 😍 🥰 😎 🤔 😭 😅 🙏 👍 👏 ❤️ 🔥 🎉 ✨ 💜 🚀".split(" ")) {
  $("emoji").append(action(emoji, () => {
    $("draft").setRangeText(emoji, $("draft").selectionStart, $("draft").selectionEnd, "end");
    $("emoji").hidden = true;
    $("draft").focus();
    resize();
  }));
  $("emoji").lastChild.type = "button";
}
$("smile").onclick = () => $("emoji").hidden = !$("emoji").hidden;
document.addEventListener("pointerdown", e => {
  if (!e.target.closest("#smile, #emoji")) $("emoji").hidden = true;
});
$("composer").onsubmit = async event => {
  event.preventDefault();
  const chat = current;
  const text = $("draft").value;
  if (!chat || !text.trim() || sending.has(chat.id) || $("composer").hidden) return;
  sending.add(chat.id);
  resize();
  notice();
  try {
    const msg = await invoke("send_message", {chatId:chat.id, text});
    if (drafts.get(chat.id) === text) drafts.delete(chat.id);
    if (current?.id === chat.id) {
      $("draft").value = drafts.get(chat.id) || "";
      if (!current.items.some(m => m.id === msg.id)) current.items.push(msg);
      $("filter").value = "";
      renderFeed(true);
      $("draft").focus();
    }
    refresh();
  } catch (err) {
    if (current?.id === chat.id) notice(String(err));
  } finally {
    sending.delete(chat.id);
    if (current) resize();
  }
};
setInterval(() => { if (!document.hidden && current?.loaded) load(); }, 5000);
setInterval(() => { if (!document.hidden && !$("inbox").hidden) refresh(); }, 30000);
invoke("auth_state").then(showAuth).catch(err => {
  showAuth({stage:"retry"});
  $("error").textContent = String(err);
});
