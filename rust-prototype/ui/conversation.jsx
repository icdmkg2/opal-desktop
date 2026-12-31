import { useEffect, useLayoutEffect, useRef, useState, useEffectEvent } from "react"
import {
  ArrowDown,
  ArrowLeft,
  ArrowUp,
  Archive,
  Bell,
  BellOff,
  Check,
  CheckCheck,
  Copy,
  CornerUpLeft,
  Ellipsis,
  File,
  Forward,
  LoaderCircle,
  Paperclip,
  Pencil,
  Pin,
  Search,
  Smile,
  Sticker,
  Users,
  Trash2,
  X,
} from "lucide-react"
import { Button } from "./components/button"
import {
  DropdownMenu as Menu,
  DropdownMenuTrigger as Trigger,
  DropdownMenuContent as MenuContent,
  DropdownMenuItem as Item,
} from "./components/dropdown-menu"
import { Avatar, Modal, Icon, ErrorNote, invoke, day, today, clock, preview, bytes } from "./common"
import { Link, MessageText } from "./text"
import { Voice } from "./voice"
import { Mic,Phone } from "lucide-react"
import { Media } from "./media"
import { StickerPicker } from "./sticker_picker"
import { applyUpdate, mergeMessages, receipt, updateDialogs } from "./state"

function Bubble({ m, chat, parent, prefs, act, onBot }) {
  const [menu, show] = useState(false)
  const read = m.id <= chat.read_outbox
  const checks = m.outgoing && chat.kind === "Private chat"
  const mine = m.reactions.find((r) => r.mine)
  const react = (emoji) => act("react", m, mine?.emoji === emoji ? "" : emoji)
  return (
    <article
      id={"m" + m.id}
      className={(m.outgoing ? "out" : "in") + (m.protected ? " protected" : "")}
      onContextMenu={(e) => {
        e.preventDefault()
        show(true)
      }}
    >
      {!m.outgoing && m.sender && m.sender !== chat.title && <strong>{m.sender}</strong>}
      {m.reply && (
        <button
          className="quote"
          onClick={() => document.getElementById("m" + m.reply)?.scrollIntoView({ block: "center" })}
        >
          {parent ? preview(parent) : "Reply to message #" + m.reply}
        </button>
      )}
      {m.attachment && (
        <Media key={m.edited + ":" + m.attachment.name} msg={m} chatId={chat.id} auto={prefs.images} />
      )}
      {m.text && (
        <span dir="auto" className="bodyText">
          <MessageText key={m.text} message={m} />
        </span>
      )}
      <time>
        {m.edited && "edited · "}
        {clock(m.timestamp, prefs.clock24)}
        {checks && (read ? <CheckCheck aria-label="Read" /> : <Check aria-label="Sent" />)}
      </time>
      {!!m.reactions.length && (
        <div className="reactions">
          {m.reactions.map((r) => (
            <button key={r.emoji} aria-pressed={r.mine} onClick={() => react(r.emoji)}>
              {r.emoji} {r.count}
            </button>
          ))}
        </div>
      )}
      {!!m.buttons?.length && (
        <div className="botButtons">
          {m.buttons.map((button, index) => (
            button.kind === "url" || button.kind === "webview" ? (
              <Link key={index} to={button.data}>{button.text}</Link>
            ) : <button key={index} onClick={() => onBot(m, button)}>{button.text}</button>
          ))}
        </div>
      )}
      <Menu open={menu} onOpenChange={show}>
        <Trigger asChild>
          <Button variant="ghost" size="icon-xs" className="bubbleMenu" aria-label="Message actions">
            <Ellipsis />
          </Button>
        </Trigger>
        <MenuContent align={m.outgoing ? "end" : "start"} onCloseAutoFocus={(e) => e.preventDefault()}>
          <div className="reactions">
            {["👍", "❤️", "😂", "🔥", "👏"].map((r) => (
              <button
                key={r}
                onClick={() => {
                  show(false)
                  react(r)
                }}
              >
                {r}
              </button>
            ))}
          </div>
          {!chat.broadcast && (
            <Item onSelect={() => act("reply", m)}>
              <CornerUpLeft />
              Reply
            </Item>
          )}
          {!!m.text && !m.protected && (
            <Item onSelect={() => act("copy", m)}>
              <Copy />
              Copy text
            </Item>
          )}
          {!m.protected && (
            <Item onSelect={() => act("forward", m)}>
              <Forward />
              Forward
            </Item>
          )}
          {m.outgoing && !m.attachment && (
            <Item onSelect={() => act("edit", m)}>
              <Pencil />
              Edit
            </Item>
          )}
          {m.outgoing && (
            <Item variant="destructive" onSelect={() => act("delete", m)}>
              <Trash2 />
              Delete
            </Item>
          )}
        </MenuContent>
      </Menu>
    </article>
  )
}

function ForwardDialog({ chats, close, send }) {
  const [q, set] = useState("")
  const [target, choose] = useState(null)
  return (
    <Modal title="Forward message" close={close}>
      <input
        className="field"
        placeholder="Search chats"
        value={q}
        onChange={(e) => set(e.target.value)}
      />
      <nav className="destinations">
        {chats
          .filter((c) => !c.broadcast && c.title.toLowerCase().includes(q.toLowerCase()))
          .map((c) => (
            <button
              className="chat"
              key={c.id}
              aria-current={target?.id === c.id}
              onClick={() => choose(c)}
            >
              <Avatar chat={c} />
              <strong>{c.title}</strong>
            </button>
          ))}
      </nav>
      <Button disabled={!target} onClick={() => send(target.id)}>
        Forward{target ? " to " + target.title : ""}
      </Button>
    </Modal>
  )
}

export function Conversation({
  chat,
  selected,
  activate,
  back,
  chats,
  feed,
  prefs,
  refresh,
  setChats,
  drafts,
  blocked,
  dial,
  groupCall,
}) {
  const chatId = chat.id
  const [items, setItems] = useState([])
  const [ready, setReady] = useState(false)
  const [older, setOlder] = useState(false)
  const [busy, setBusy] = useState(false)
  const [error, setError] = useState("")
  const [typing, setTyping] = useState(false)
  const [query, search] = useState(null)
  const [results, setResults] = useState(null)
  const [dialog, show] = useState(null)
  const [bottom, setBottom] = useState(true)
  const [focused, setFocused] = useState(document.hasFocus())
  const [draft, setDraft] = useState(() => drafts.get(chatId) || { text: "" })
  const pane = useRef(),
    input = useRef(),
    stick = useRef(true),
    beforeHeight = useRef(0),
    typingTimer = useRef()
  const lastTyping = useRef(0)
  const loading = useRef(false),
    queued = useRef([]),
    lastRead = useRef(0)
  const { text, file, editing, reply, silent, sending } = draft
  const inSearch = !!query?.trim()
  const displayed = inSearch ? results || [] : items
  const byId = new Map(items.map((m) => [m.id, m]))
  const close = () => show(null)
  const fail = (e) => setError(String(e))
  function change(patch) {
    const next = { ...draft, ...patch }
    drafts.set(chatId, next)
    setDraft(next)
  }
  async function load(previous = false) {
    if (loading.current) return
    loading.current = true
    queued.current = []
    setBusy(true)
    try {
      const page = await invoke("list_messages", { chatId, before: previous ? items[0]?.id : null })
      const updates = queued.current
      if (previous) beforeHeight.current = pane.current?.scrollHeight || 0
      if (previous || !ready || page.length < 50) setOlder(page.length === 50)
      setItems((old) => {
        const base = previous
          ? mergeMessages(page, old)
          : mergeMessages(
              old.filter((m) => page.length === 50 && m.id < page[0].id),
              page,
            )
        return updates.reduce((list, e) => applyUpdate(chat, list, e), base)
      })
      setReady(true)
    } catch (e) {
      fail(e)
    } finally {
      loading.current = false
      setBusy(false)
    }
  }
  const handle = useEffectEvent((e) => {
    if (e.type === "refresh") {
      load()
      return
    }
    if (e.type === "typing" && e.chat === chatId) {
      setTyping(e.active)
      clearTimeout(typingTimer.current)
      typingTimer.current = setTimeout(() => setTyping(false), 5500)
      return
    }
    if (e.chat !== chatId && e.type !== "delete") return
    if (loading.current) queued.current.push(e)
    setItems((old) => applyUpdate(chat, old, e))
    if (e.type !== "message") setResults((old) => old && applyUpdate(chat, old, e))
  })
  useEffect(() => {
    feed.current = (e) => handle(e)
    load()
    const focus = () => setFocused(document.hasFocus() && !document.hidden)
    const changed = (e) => {
      if (e.detail === chatId) setDraft(drafts.get(chatId) || { text: "" })
    }
    window.addEventListener("draft", changed)
    window.addEventListener("focus", focus)
    window.addEventListener("blur", focus)
    document.addEventListener("visibilitychange", focus)
    return () => {
      clearTimeout(typingTimer.current)
      feed.current = null
      window.removeEventListener("draft", changed)
      window.removeEventListener("focus", focus)
      window.removeEventListener("blur", focus)
      document.removeEventListener("visibilitychange", focus)
    }
  }, [])
  function scroll() {
    const p = pane.current
    stick.current = p.scrollHeight - p.scrollTop - p.clientHeight < 45
    setBottom(stick.current)
  }
  function latest() {
    const p = pane.current
    p.scrollTop = p.scrollHeight
    scroll()
  }
  useLayoutEffect(() => {
    if (beforeHeight.current) {
      pane.current.scrollTop += pane.current.scrollHeight - beforeHeight.current
      beforeHeight.current = 0
      scroll()
    } else if (stick.current) latest()
  }, [items, results, inSearch])
  useEffect(() => {
    const observer = new ResizeObserver(() => {
      if (stick.current) latest()
    })
    observer.observe(pane.current.firstChild)
    return () => observer.disconnect()
  }, [])
  useEffect(() => {
    const maxId = receipt(chat, items, focused, bottom, selected, prefs.read)
    if (!ready || !maxId || maxId <= lastRead.current || blocked || dialog || query !== null) return
    const timer = setTimeout(() => {
      if (
        !document.hasFocus() ||
        document.hidden ||
        !stick.current ||
        document.querySelector('[role="dialog"]')
      )
        return
      lastRead.current = maxId
      invoke("mark_read", { chatId, maxId })
        .then(() => {
          setChats((list) =>
            updateDialogs(list, {
              type: "inbox",
              chat: chatId,
              max: maxId,
              unread: 0,
              local: true,
              top: chat.top,
              previous: chat.unread,
            }),
          )
        })
        .catch((e) => {
          lastRead.current = 0
          fail(e)
        })
    }, 500)
    return () => clearTimeout(timer)
  }, [items, chat.read_inbox, selected, bottom, focused, prefs.read, blocked, dialog, query, ready])
  useEffect(() => {
    setResults(null)
    stick.current = true
    if (!inSearch) return
    let active = true
    const timer = setTimeout(
      () =>
        invoke("search", { chatId, query })
          .then((data) => {
            if (active) setResults(data)
          })
          .catch((e) => {
            if (active) {
              fail(e)
              setResults([])
            }
          }),
      350,
    )
    return () => {
      active = false
      clearTimeout(timer)
    }
  }, [query])
  useLayoutEffect(() => {
    if (!input.current) return
    input.current.style.height = "auto"
    input.current.style.height = input.current.scrollHeight + "px"
    if (stick.current) latest()
  }, [text, file, reply, editing])
  async function changeChat(action, enabled) {
    try {
      await invoke("change_chat", { chatId, action, enabled })
      refresh()
    } catch (e) {
      fail(e)
    }
  }
  async function act(action, m, value) {
    if (action === "copy") {
      navigator.clipboard.writeText(m.text).catch(fail)
      return
    }
    if (action === "reply" || action === "edit") {
      if (sending || editing || (action === "edit" && file)) return
      change(action === "edit" ? { editing: m, text: m.text, original: text, reply: null } : { reply: m })
      input.current?.focus()
      return
    }
    if (value === undefined) {
      show({ action, m })
      return
    }
    close()
    try {
      await invoke("update_message", { chatId, id: m.id, action, value })
      if (action === "delete") handle({ type: "delete", ids: [m.id], chat: chatId })
      if (action === "react") load()
      refresh()
    } catch (e) {
      fail(e)
    }
  }
  async function bot(m, button) {
    try {
      if (button.kind === "switch") {
        change({ text: button.data || "" })
        input.current?.focus()
        return
      }
      if (button.kind === "copy") {
        await navigator.clipboard.writeText(button.data || "")
        return
      }
      const result = await invoke("bot_button", {
        chatId,
        messageId: m.id,
        kind: button.kind,
        callback: button.callback,
      })
      if (result.message || result.invoice || result.url) show({ action: "payment", result: { ...result, messageId: m.id } })
      if (button.kind === "callback") load()
    } catch (e) {
      fail(e)
    }
  }
  async function choose() {
    try {
      const picked = await invoke("choose_file")
      if (picked) change({ file: picked, photo: /\.(png|jpe?g)$/i.test(picked.name) })
    } catch (e) {
      fail(e)
    }
  }
  async function submit(e) {
    e.preventDefault()
    if (sending || (!text.trim() && !file)) return
    setError("")
    change({ sending: true })
    try {
      if (editing) {
        await invoke("update_message", { chatId, id: editing.id, action: "edit", value: text })
        handle({ type: "edit", chat: chatId, message: { ...editing, text, entities: [], edited: true } })
      } else {
        const message = await invoke("send_message", {
          chatId,
          text,
          reply: reply?.id ?? null,
          attachment: file?.key ?? null,
          asPhoto: !!draft.photo,
          silent: !!silent,
        })
        stick.current = true
        if (feed.current) feed.current({ type: "message", chat: chatId, message })
      }
      drafts.set(chatId, { text: editing ? draft.original : "" })
      search(null)
      refresh()
    } catch (e) {
      drafts.set(chatId, draft)
      fail(e)
    } finally {
      window.dispatchEvent(new CustomEvent("draft", { detail: chatId }))
      requestAnimationFrame(() => input.current?.focus())
    }
  }
  return (
    <section className="thread">
      <header className="glass">
        <Icon title="Back to chats" className="back" onClick={back}>
          <ArrowLeft />
        </Icon>
        <Avatar chat={chat} />
        <div className="details">
          <strong>{chat.title}</strong>
          <small>{typing ? "typing…" : chat.subtitle}</small>
        </div>
        {chat.kind==="Private chat" && <Icon title="Voice call" disabled={!dial} onClick={()=>dial(chat)}><Phone/></Icon>}
        {(chat.kind === "Group" || chat.kind === "Channel") && <Icon title="Group video call" disabled={!groupCall} onClick={()=>groupCall(chat)}><Users/></Icon>}
        <Icon title="Search messages" onClick={() => search(query === null ? "" : null)}>
          <Search />
        </Icon>
        <Menu>
          <Trigger asChild>
            <Button size="icon" variant="ghost" aria-label="Chat options" className="icon">
              <Ellipsis />
            </Button>
          </Trigger>
          <MenuContent align="end">
            <Item onSelect={() => changeChat("mute", !chat.muted)}>
              {chat.muted ? <Bell /> : <BellOff />}
              {chat.muted ? "Unmute" : "Mute"}
            </Item>
            <Item onSelect={() => changeChat("pin", !chat.pinned)}>
              <Pin />
              {chat.pinned ? "Unpin" : "Pin chat"}
            </Item>
            <Item onSelect={() => changeChat("archive", !chat.archived)}>
              <Archive />
              {chat.archived ? "Unarchive" : "Archive"}
            </Item>
          </MenuContent>
        </Menu>
      </header>
      {query !== null && (
        <label className="search glass">
          <Search />
          <input
            autoFocus
            type="search"
            placeholder="Search this conversation"
            value={query}
            onChange={(e) => search(e.target.value)}
            onKeyDown={(e) => {
              if (e.key === "Escape") search(null)
            }}
          />
          <Icon title="Close search" onClick={() => search(null)}>
            <X />
          </Icon>
        </label>
      )}
      <div
        className="history"
        ref={pane}
        onScroll={scroll}
        onPointerDown={() => {
          if (!selected) activate()
        }}
      >
        <div className="feed">
          {older && !inSearch && (
            <Button className="chip glass" variant="ghost" disabled={busy} onClick={() => load(true)}>
              Older messages
            </Button>
          )}
          {!displayed.length && (
            <span className="chip glass">
              {inSearch
                ? results
                  ? "No matches"
                  : "Searching…"
                : busy
                  ? "Loading messages…"
                  : ready
                    ? "No messages yet"
                    : "Couldn’t load messages"}
            </span>
          )}
          {displayed.map((m, i) => (
            <div className="entry" key={m.id}>
              {(!i || day(m.timestamp) !== day(displayed[i - 1].timestamp)) && (
                <span className="chip glass">
                  {day(m.timestamp) === today() ? "Today" : day(m.timestamp)}
                </span>
              )}
              <Bubble {...{ chat, prefs, m, act, onBot: bot }} parent={byId.get(m.reply)} />
            </div>
          ))}
        </div>
      </div>
      {!bottom && (
        <Icon title="Latest messages" onClick={latest} className="jump glass">
          <ArrowDown />
        </Icon>
      )}
      <ErrorNote error={error} clear={() => setError("")} />
      {!chat.broadcast && (
        <form
          className="composer glass"
          onSubmit={submit}
          onPointerDown={() => {
            if (!selected) activate()
          }}
        >
          {(reply || editing) && (
            <div className="context">
              <span>
                {editing ? "Edit message" : "Reply"} · {preview(reply || editing)}
              </span>
              <Icon
                title="Cancel"
                disabled={sending}
                onClick={() =>
                  change({ reply: null, editing: null, text: editing ? draft.original : text })
                }
              >
                <X />
              </Icon>
            </div>
          )}
          {file && (
            <div className="context">
              <File />
              <span>
                {file.name} · {bytes(file.size)}
              </span>
              {/\.(png|jpe?g)$/i.test(file.name) && (
                <label>
                  <input
                    type="checkbox"
                    checked={draft.photo}
                    disabled={sending}
                    onChange={(e) => change({ photo: e.target.checked })}
                  />{" "}
                  Photo
                </label>
              )}
              <Icon
                title="Remove file"
                disabled={sending}
                onClick={() => {
                  invoke("forget_file", { key: file.key })
                  change({ file: null })
                }}
              >
                <X />
              </Icon>
            </div>
          )}
          <div className="composeRow">
            <Icon title="Attach file" disabled={!!file || !!editing || sending} onClick={choose}>
              <Paperclip />
            </Icon>
            <textarea
              ref={input}
              placeholder={file ? "Add a caption…" : "Message"}
              aria-label="Message"
              dir="auto"
              rows={1}
              maxLength={file ? 1024 : 4096}
              value={text}
              disabled={sending}
              onChange={(e) => {
                change({ text: e.target.value })
                if (
                  prefs.typing &&
                  e.target.value &&
                  !editing &&
                  Date.now() - lastTyping.current > 5000
                ) {
                  lastTyping.current = Date.now()
                  invoke("typing", { chatId }).catch(() => {})
                }
              }}
              onKeyDown={(e) => {
                if (
                  e.key === "Enter" &&
                  !e.nativeEvent.isComposing &&
                  !e.shiftKey &&
                  (prefs.enter || e.ctrlKey || e.metaKey)
                ) {
                  e.preventDefault()
                  submit(e)
                }
              }}
            />
            <Menu>
              <Trigger asChild>
                <Button
                  type="button"
                  variant="ghost"
                  size="icon"
                  disabled={sending}
                  className="icon"
                  aria-label="Emoji"
                >
                  <Smile />
                </Button>
              </Trigger>
              <MenuContent
                className="emojis"
                onCloseAutoFocus={(e) => {
                  e.preventDefault()
                  input.current?.focus()
                }}
              >
                {"😀 😂 🥹 😍 🥰 😎 🤔 😭 😅 🙏 👍 👏 ❤️ 🔥 🎉 ✨ 💜 🚀 😘 🫡 🫶 😬 🤣 🥲"
                  .split(" ")
                  .map((r) => (
                    <Item
                      key={r}
                      onSelect={() => {
                        const el = input.current
                        el.setRangeText(r, el.selectionStart, el.selectionEnd, "end")
                        change({ text: el.value })
                      }}
                    >
                      {r}
                    </Item>
                  ))}
              </MenuContent>
            </Menu>
            <Icon title="Stickers" disabled={sending || !!editing || !!file} onClick={() => show({ action: "stickers" })}>
              <Sticker />
            </Icon>
            {!editing && (
              <Icon
                title={silent ? "Send with sound" : "Send silently"}
                aria-pressed={!!silent}
                disabled={sending}
                onClick={() => change({ silent: !silent })}
              >
                {silent ? <BellOff /> : <Bell />}
              </Icon>
            )}
            {!file && !editing && !text.trim() && <Icon title="Record voice message" disabled={sending} onClick={()=>show({action:"voice"})}><Mic/></Icon>}
            <Button
              type="submit"
              className="send"
              size="icon"
              aria-label={editing ? "Save edit" : "Send message"}
              disabled={sending || (!file && !text.trim())}
            >
              {sending ? <LoaderCircle className="animate-spin" /> : editing ? <Check /> : <ArrowUp />}
            </Button>
          </div>
        </form>
      )}
      {dialog?.action==="voice" && <Voice {...{chat,reply,silent,close}} sent={message=>{
        change({reply:null,silent:false});stick.current=true;feed.current?.({type:"message",chat:chatId,message});refresh();close()
      }}/>}
      {dialog?.action === "stickers" && <StickerPicker chat={chat} close={close} sent={() => { refresh(); load() }} />}
      {dialog?.action === "payment" && (
        <Modal title={dialog.result.title || "Bot response"} close={() => !dialog.pending && close()}>
          <p>{dialog.result.description || dialog.result.message}</p>
          {dialog.result.invoice && <p>{dialog.result.invoice.test && "Test · "}{dialog.result.kind === "stars"
            ? dialog.result.invoice.total + " Stars"
            : dialog.result.invoice.total + " minor units · " + dialog.result.invoice.currency}</p>}
          <ErrorNote error={dialog.error} />
          {dialog.result.kind === "stars" && <Button disabled={dialog.pending} onClick={async () => {
            show({ ...dialog, pending: true })
            try {
              await invoke("pay_stars", { chatId, messageId: dialog.result.messageId, formId: dialog.result.form_id })
              close()
              refresh()
            } catch (e) {
              show({ ...dialog, error: String(e) })
            }
          }}>Pay {dialog.result.invoice.total} Stars</Button>}
          {dialog.result.url && <Link to={dialog.result.url}>{dialog.result.invoice ? "Open checkout" : "Open link"}</Link>}
        </Modal>
      )}
      {dialog?.action === "delete" && (
        <Modal title="Delete for everyone?" close={close}>
          <p>Telegram will remove this message for everyone. This can’t be undone.</p>
          <Button variant="destructive" onClick={() => act("delete", dialog.m, "")}>
            Delete for everyone
          </Button>
        </Modal>
      )}
      {dialog?.action === "forward" && (
        <ForwardDialog {...{ chats, close }} send={(target) => act("forward", dialog.m, target)} />
      )}
    </section>
  )
}
