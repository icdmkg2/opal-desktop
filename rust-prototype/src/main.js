const { invoke } = window.__TAURI__.core;

const loginScreen = document.querySelector("#login-screen");
const appShell = document.querySelector(".app-shell");
const loginForm = document.querySelector("#login-form");
const loginInput = document.querySelector("#login-input");
const loginCopy = document.querySelector("#login-copy");
const loginStatus = document.querySelector("#login-status");
const loginFieldLabel = document.querySelector("#login-field-label");
let loginStage = "phone";

const chatList = document.querySelector("#chat-list");
const messages = document.querySelector("#messages");
const messageInput = document.querySelector("#message-input");
const composer = document.querySelector("#composer");
const status = document.querySelector("#status");
const searchInput = document.querySelector("#search-input");
const conversationTitle = document.querySelector("#conversation-title");
const conversationSubtitle = document.querySelector("#conversation-subtitle");
const conversationAvatar = document.querySelector("#conversation-avatar");
const emptyState = document.querySelector("#empty-state");

let chats = [];
let activeChatId = "rust";

function activeChat() {
  return chats.find((chat) => chat.id === activeChatId);
}

function renderChats() {
  const query = searchInput.value.trim().toLowerCase();
  const visibleChats = chats.filter((chat) =>
    `${chat.title} ${chat.preview}`.toLowerCase().includes(query),
  );
  chatList.innerHTML = visibleChats.map((chat) => `
    <button class="chat ${chat.id === activeChatId ? "active" : ""}" type="button" data-chat-id="${chat.id}">
      <span class="avatar" style="--avatar-color: ${chat.accent}">${chat.avatar}</span>
      <span class="chat-copy">
        <strong>${chat.title}</strong>
        <small>${chat.preview}</small>
      </span>
      <span class="chat-meta">
        <time>${chat.updated_at}</time>
        ${chat.unread ? `<b>${chat.unread}</b>` : ""}
      </span>
    </button>
  `).join("");
  chatList.querySelectorAll("[data-chat-id]").forEach((button) => {
    button.addEventListener("click", () => selectChat(button.dataset.chatId));
  });
}

function renderConversationHeader() {
  const chat = activeChat();
  if (!chat) return;
  conversationTitle.textContent = chat.title;
  conversationSubtitle.textContent = chat.subtitle;
  conversationAvatar.textContent = chat.avatar;
  conversationAvatar.style.setProperty("--avatar-color", chat.accent);
}

function renderMessage(message) {
  const element = document.createElement("div");
  element.className = `message-row ${message.outgoing ? "outgoing" : "incoming"}`;
  const bubble = document.createElement("div");
  bubble.className = "message-bubble";
  bubble.dataset.messageId = message.id;
  const text = document.createElement("span");
  text.textContent = message.text;
  const time = document.createElement("time");
  time.textContent = message.timestamp.includes(":") ? message.timestamp : "now";
  bubble.append(text, time);
  element.append(bubble);
  messages.append(element);
}

async function loadMessages() {
  messages.querySelectorAll(".message-row").forEach((message) => message.remove());
  const storedMessages = await invoke("list_messages", { chatId: activeChatId });
  emptyState.hidden = storedMessages.length !== 0;
  storedMessages.forEach(renderMessage);
  messages.scrollTop = messages.scrollHeight;
}

async function loadChats() {
  chats = await invoke("list_chats");
  activeChatId = chats[0]?.id || "";
  renderChats();
  renderConversationHeader();
  if (activeChatId) await loadMessages();
}

async function selectChat(chatId) {
  activeChatId = chatId;
  renderChats();
  renderConversationHeader();
  messageInput.focus();
  await loadMessages();
}

composer.addEventListener("submit", async (event) => {
  event.preventDefault();
  const text = messageInput.value;
  if (!text.trim()) return;
  try {
    const message = await invoke("send_message", { chatId: activeChatId, text });
    renderMessage(message);
    messageInput.value = "";
    messages.scrollTop = messages.scrollHeight;
    const chat = activeChat();
    chat.preview = message.text;
    chat.updated_at = "now";
    renderChats();
    status.textContent = "Message saved locally by Rust";
  } catch (error) {
    status.textContent = error;
  }
});

messageInput.addEventListener("keydown", (event) => {
  if (event.key === "Enter" && !event.shiftKey) {
    event.preventDefault();
    composer.requestSubmit();
  }
});

searchInput.addEventListener("input", renderChats);

document.querySelector("#new-chat").addEventListener("click", () => {
  status.textContent = "New chats will be added with the account service";
  searchInput.focus();
});

document.querySelector("#menu-button").addEventListener("click", () => {
  document.querySelector(".sidebar").classList.toggle("compact");
});

function setLoginStage(stage, message = "") {
  loginStage = stage;
  loginInput.value = "";
  loginStatus.textContent = message;
  if (stage === "configuration") {
    loginFieldLabel.textContent = "Configuration required";
    loginInput.disabled = true;
    loginInput.placeholder = "Set TG_ID and TG_HASH, then restart";
    loginCopy.textContent = "Set the TG_ID and TG_HASH environment variables before launching the app.";
    return;
  }
  loginInput.disabled = false;
  if (stage === "phone") {
    loginFieldLabel.textContent = "Phone number";
    loginInput.type = "tel";
    loginInput.placeholder = "+1 555 123 4567";
    loginCopy.textContent = "Use the phone number connected to your Telegram account.";
  } else if (stage === "code") {
    loginFieldLabel.textContent = "Login code";
    loginInput.type = "text";
    loginInput.inputMode = "numeric";
    loginInput.placeholder = "12345";
    loginCopy.textContent = "Telegram sent a login code to your active session or SMS.";
  } else {
    loginFieldLabel.textContent = "Two-step verification password";
    loginInput.type = "password";
    loginInput.placeholder = "Password";
    loginCopy.textContent = "Your account has two-step verification enabled.";
  }
}

loginForm.addEventListener("submit", async (event) => {
  event.preventDefault();
  loginStatus.textContent = "Connecting to Telegram…";
  try {
    const value = loginInput.value;
    let state;
    if (loginStage === "phone") {
      await invoke("request_login_code", { phone: value });
      setLoginStage("code");
      return;
    }
    if (loginStage === "code") {
      state = await invoke("submit_login_code", { code: value });
    } else {
      state = await invoke("submit_password", { password: value });
    }
    if (state.stage === "password") {
      setLoginStage("password");
    } else if (state.authorized) {
      loginScreen.hidden = true;
      appShell.hidden = false;
      await loadChats();
      loginStatus.textContent = "Signed in";
      status.textContent = `Signed in as ${state.user_name || "your Telegram account"}`;
    }
  } catch (error) {
    loginStatus.textContent = error;
  }
});

async function start() {
  appShell.hidden = true;
  loginScreen.hidden = false;
  try {
    const state = await invoke("auth_state");
    if (!state.configured) {
      setLoginStage("configuration");
      return;
    }
    if (!state.authorized) {
      setLoginStage("phone");
      return;
    }
    loginScreen.hidden = true;
    appShell.hidden = false;
    await loadChats();
    status.textContent = `Signed in as ${state.user_name || "your Telegram account"}`;
  } catch (error) {
    setLoginStage("configuration", error);
  }
}

start();
