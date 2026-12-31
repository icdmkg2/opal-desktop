const { invoke } = window.__TAURI__.core;

const chats = [
  { name: "Saved Messages", preview: "A safe place to start", time: "Now", active: true },
  { name: "Rust Rewrite", preview: "Prototype planning", time: "10:42" },
  { name: "Telegram Desktop", preview: "Cross-platform notes", time: "09:18" },
];

const chatList = document.querySelector("#chat-list");
const messages = document.querySelector("#messages");
const messageInput = document.querySelector("#message-input");
const composer = document.querySelector("#composer");
const status = document.querySelector("#status");

function renderChats() {
  chatList.innerHTML = chats.map((chat) => `
    <button class="chat ${chat.active ? "active" : ""}" type="button">
      <span class="avatar">${chat.name.slice(0, 1)}</span>
      <span class="chat-copy">
        <strong>${chat.name}</strong>
        <small>${chat.preview}</small>
      </span>
      <time>${chat.time}</time>
    </button>
  `).join("");
}

function renderMessage(message) {
  const element = document.createElement("p");
  element.className = `message ${message.incoming ? "incoming" : "outgoing"}`;
  element.dataset.messageId = message.id;
  element.textContent = message.text;
  messages.append(element);
}

async function loadMessages() {
  const storedMessages = await invoke("list_messages");
  storedMessages.forEach(renderMessage);
  messages.scrollTop = messages.scrollHeight;
}

composer.addEventListener("submit", async (event) => {
  event.preventDefault();
  try {
    const message = await invoke("send_message", { text: messageInput.value });
    renderMessage(message);
    messageInput.value = "";
    messages.scrollTop = messages.scrollHeight;
    status.textContent = "Stored by the Rust message service";
  } catch (error) {
    status.textContent = error;
  }
});

async function loadStatus() {
  const info = await invoke("prototype_status");
  status.textContent = `${info.backend} · ${info.transport}`;
}

renderChats();
loadStatus();
loadMessages();
