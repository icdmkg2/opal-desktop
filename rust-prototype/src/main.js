const { invoke } = window.__TAURI__.core;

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

async function start() {
  chats = await invoke("list_chats");
  renderChats();
  renderConversationHeader();
  await loadMessages();
  const info = await invoke("prototype_status");
  status.textContent = `${info.backend} · ${info.transport}`;
}

start();
