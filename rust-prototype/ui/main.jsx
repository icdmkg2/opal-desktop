import { useEffect, useState, useRef, useEffectEvent } from "react"
import { createRoot } from "react-dom/client"
import {
  Settings2,
  Settings as Gear,
  MessageCircle,
  Search,
  PenSquare,
  Archive,
  Bookmark,
  RefreshCw,
  Pin,
  BellOff,
  Plus,
  Moon,
  Sun,
  Users, CircleDashed, UserRoundPlus, Phone, LockKeyhole,
} from "lucide-react"
import { Button } from "./components/button"
import { Tabs, TabsList, TabsTrigger } from "./components/tabs"
import {
  Login,
  Icon,
  ErrorNote,
  Modal,
  Avatar,
  day,
  today,
  clock,
  preview,
  invoke,
  listen,
} from "./common"
import { Calls, CallHistory } from "./calls"
import { Stories } from "./stories"
import { Accounts, slot, preferenceKey } from "./accounts"
import { Settings, defaults } from "./settings"
import { Conversation } from "./conversation"
import { GroupCall } from "./group_calls"
import { Secrets } from "./secrets"
import { updateDialogs } from "./state"
import logo from "./opal.png"
import "./style.css"

const narrow = matchMedia("(max-width: 720px)")
const system = matchMedia("(prefers-color-scheme: dark)")

function NewChat({ close, open }) {
  const [error, setError] = useState("")
  const [busy, setBusy] = useState(false)
  async function lookup(e) {
    e.preventDefault()
    setBusy(true)
    try {
      open(await invoke("find_user", { username: e.currentTarget.elements.username.value }))
      close()
    } catch (e) {
      setError(String(e))
      setBusy(false)
    }
  }
  return (
    <Modal title="New chat" close={close}>
      <form className="profile" onSubmit={lookup}>
        <input name="username" className="field" placeholder="@username" required autoFocus />
        <ErrorNote error={error} />
        <Button disabled={busy}>Open chat</Button>
      </form>
    </Modal>
  )
}

function App() {
  const [account, rename] = useState("")
  const [prefs, setPrefs] = useState(() => ({
    ...defaults,
    ...JSON.parse(localStorage.getItem(preferenceKey) || "{}"),
  }))
  useEffect(()=>{if(account)localStorage.setItem("opal-name-"+slot,account)},[account])
  const [dark, setDark] = useState(system.matches)
  useEffect(() => {
    const update = () => setDark(system.matches)
    system.addEventListener("change", update)
    return () => system.removeEventListener("change", update)
  }, [])
  useEffect(() => {
    localStorage.setItem(preferenceKey, JSON.stringify(prefs))
    const html = document.documentElement
    html.classList.toggle("dark", prefs.theme === "system" ? dark : prefs.theme === "dark")
    html.dataset.accent = prefs.accent
    html.dataset.wall = prefs.wallpaper
    html.classList.toggle("solid", !prefs.glass)
    html.classList.toggle("compact", prefs.compact)
    html.style.setProperty("--message-size", prefs.size + "px")
  }, [prefs, dark])
  return account ? <Inbox {...{ account, rename, prefs, setPrefs }} /> : <Login ready={rename} />
}

function Inbox({ account, rename, prefs, setPrefs }) {
  const [chats, setChats] = useState([])
  const [selection, select] = useState(null)
  const [contacts, setContacts] = useState([])
  const [fetching, setFetching] = useState(false)
  const [folder, setFolder] = useState("Chats")
  const [tab, setTab] = useState("All")
  const [query, search] = useState("")
  const [call,setCall]=useState(null)
  const [groupChat,setGroupChat]=useState(null)
  const dial=chat=>{if(!call){setModal("");setCall({stage:"confirm",user:chat.id,title:chat.title})}}
  const groupCall=chat=>{setModal("");setGroupChat(chat)}
  const [modal, setModal] = useState("")
  const [error, setError] = useState("")
  const [loading, setLoading] = useState(true)
  const [alert, notify] = useState(null)
  const [connected, connect] = useState(false)
  const limit = useRef(100),
    pending = useRef(false),
    again = useRef(false)
  const alerts = useRef(),
    syncTimer = useRef(),
    feed = useRef(),
    drafts = useRef(new Map())
  const active = chats.find((c) => c.id === selection?.chat.id) || selection?.chat
  const first = useRef(true)
  const changes = useRef([])
  const open = (chat, user = true) => select({ chat, user })
  const close = () => setModal("")
  const syncSoon = () => {
    if (!syncTimer.current)
      syncTimer.current = setTimeout(() => {
        syncTimer.current = null
        refresh()
      }, 1300)
  }
  async function refresh() {
    if (pending.current) {
      again.current = true
      return
    }
    pending.current = true
    changes.current = []
    setLoading(true)
    try {
      const list = await invoke("list_chats", { limit: limit.current })
      setChats(changes.current.reduce(updateDialogs, list))
      if (first.current && !narrow.matches && list.length)
        open(list.find((c) => !c.archived) || list[0], false)
      first.current = false
      setError("")
    } catch (e) {
      setError(String(e))
    } finally {
      pending.current = false
      setLoading(false)
      if (again.current) {
        again.current = false
        syncSoon()
      }
    }
  }
  const receive = useEffectEvent((e) => {
    if (e.type === "retry") {
      connect(false)
      return
    }
    connect(true)
    feed.current?.(e)
    if (e.type === "typing" || e.type === "reaction") return
    const chat = chats.find((c) => c.id === e.chat)
    if (pending.current) changes.current.push(e)
    if (chat) setChats((old) => updateDialogs(old, e))
    if ((!chat && e.type === "message") || ["dialogs", "delete"].includes(e.type)) syncSoon()
    if (
      e.type === "message" &&
      chat &&
      !chat.muted &&
      !chat.archived &&
      !e.message.outgoing &&
      e.message.id > chat.top &&
      active?.id !== e.chat
    ) {
      if (prefs.banner) {
        notify({ chat, text: preview(e.message) })
        clearTimeout(alerts.current)
        alerts.current = setTimeout(() => notify(null), 4500)
      }
      if (prefs.sound) {
        const ctx = new AudioContext(),
          tone = ctx.createOscillator(),
          volume = ctx.createGain()
        tone.frequency.value = 740
        volume.gain.value = 0.05
        volume.gain.exponentialRampToValueAtTime(0.001, ctx.currentTime + 0.18)
        tone.connect(volume).connect(ctx.destination)
        tone.onended = () => ctx.close()
        tone.start()
        tone.stop(ctx.currentTime + 0.2)
      }
    }
  })
  useEffect(() => {
    const stop = listen("telegram", ({ payload }) => receive(payload))
    stop
      .then(() => invoke("subscribe"))
      .then(() => connect(true))
      .catch((e) => setError(String(e)))
    refresh()
    const reconcile = () => {
      if (!document.hidden) {
        refresh()
        feed.current?.({ type: "refresh" })
      }
    }
    const interval = setInterval(reconcile, 90000)
    document.addEventListener("visibilitychange", reconcile)
    return () => {
      stop.then((off) => off())
      clearInterval(interval)
      clearTimeout(alerts.current)
      clearTimeout(syncTimer.current)
      document.removeEventListener("visibilitychange", reconcile)
    }
  }, [])
  useEffect(() => {
    if (folder !== "Contacts" && folder !== "Saved") return
    let active = true
    setContacts([])
    setFetching(true)
    invoke("contacts", { saved: folder === "Saved" })
      .then((rows) => {
        if (active) setContacts(rows.sort((a, b) => a.title.localeCompare(b.title)))
      })
      .catch((e) => {
        if (active) setError(String(e))
      })
      .finally(() => {
        if (active) setFetching(false)
      })
    return () => {
      active = false
    }
  }, [folder])
  const switchFolder = (name) => {
    setFolder(name)
    search("")
    setTab("All")
    if (narrow.matches) select(null)
  }
  const directory = folder === "Contacts" || folder === "Saved"
  const rows = (
    directory ? contacts.map((user) => chats.find((c) => c.id === user.id) || user) : chats
  ).filter((c) => {
    if (directory && !query.trim()) return true
    if (query.trim())
      return (c.title + " " + c.subtitle).toLowerCase().includes(query.trim().toLowerCase())
    if (folder === "Saved") return c.kind === "Personal notes"
    if (folder === "Archive") return c.archived

    if (c.archived) return false
    return (
      tab === "All" ||
      (tab === "Unread" && c.unread > 0) ||
      (tab === "Groups" && c.kind === "Group") ||
      (tab === "Channels" && c.broadcast)
    )
  })
  const themeDark = prefs.theme === "dark" || (prefs.theme === "system" && system.matches)
  return (
    <main className={active ? "opened" : ""}>
      <aside className="rail glass">
        <img src={logo} alt="Opal" width="36" />
        {[
          ["Chats", MessageCircle],
          ["Contacts", Users],
          ["Archive", Archive],
          ["Saved", Bookmark],
        ].map(([name, Symbol]) => (
          <Icon key={name} title={name} aria-pressed={folder === name} onClick={() => switchFolder(name)}>
            <Symbol />
          </Icon>
        ))}
        <Icon title="Calls" disabled={!!call} onClick={()=>setModal("calls")}><Phone/></Icon>
        <Icon title="Stories" onClick={()=>setModal("stories")}><CircleDashed/></Icon>
        <Icon title="Secret chats" onClick={()=>setModal("secrets")}><LockKeyhole/></Icon>
        <div className="grow" />
        <Icon title="Accounts" onClick={()=>setModal("accounts")}><UserRoundPlus/></Icon>
        <Icon
          title="Toggle theme"
          onClick={() => setPrefs({ ...prefs, theme: themeDark ? "light" : "dark" })}
        >
          {themeDark ? <Sun /> : <Moon />}
        </Icon>
        <Icon title="Settings" onClick={() => setModal("settings")}>
          <Gear />
        </Icon>
      </aside>
      <aside className="sidebar glass">
        <header>
          <h1>{folder}</h1>
          <Icon
            title="Refresh chats"
            disabled={loading}
            onClick={() => {
              refresh()
              feed.current?.({ type: "refresh" })
            }}
          >
            <RefreshCw className={loading ? "animate-spin" : ""} />
          </Icon>
          <Icon title="New chat" onClick={() => setModal("new")}>
            <PenSquare />
          </Icon>
        </header>
        <label className="search">
          <Search />
          <input
            type="search"
            placeholder="Search chats"
            value={query}
            onChange={(e) => search(e.target.value)}
          />
        </label>
        {folder === "Chats" && !query && (
          <Tabs value={tab} onValueChange={setTab}>
            <TabsList className="w-full">
              {["All", "Unread", "Groups", "Channels"].map((t) => (
                <TabsTrigger key={t} value={t}>
                  {t}
                </TabsTrigger>
              ))}
            </TabsList>
          </Tabs>
        )}
        <ErrorNote error={error} clear={() => setError("")} />
        <nav aria-label="Chats" key={folder + tab}>
          {rows.map((c) => (
            <button
              key={c.id}
              className="chat"
              aria-current={c.id === active?.id}
              onClick={() => open(c)}
            >
              <Avatar chat={c} />
              <div className="details">
                <strong>{c.title}</strong>
                <small>{prefs.previews ? c.preview || c.subtitle : c.subtitle}</small>
              </div>
              <div className="meta">
                <time>
                  {c.updated_at &&
                    (day(c.updated_at) === today()
                      ? clock(c.updated_at, prefs.clock24)
                      : new Date(c.updated_at * 1000).toLocaleDateString([], {
                          month: "short",
                          day: "numeric",
                        }))}
                </time>
                <span>
                  {c.muted && <BellOff />}
                  {c.pinned && <Pin />}
                  {!!c.unread && <b>{c.unread}</b>}
                </span>
              </div>
            </button>
          ))}
          {!rows.length && (
            <p className="empty">
              {loading || (directory && fetching) ? "Loading chats…" : "No matching chats"}
            </p>
          )}
          {!directory && chats.length >= limit.current && limit.current < 1000 && (
            <Button
              disabled={loading}
              variant="ghost"
              onClick={() => {
                limit.current += 100
                refresh()
              }}
            >
              <Plus />
              Load more chats
            </Button>
          )}
        </nav>
        <button className="account" onClick={() => setModal("settings")}>
          <em className={connected ? "live" : ""} />
          <strong>{account}</strong>
          <Settings2 />
        </button>
      </aside>
      {active ? (
        <Conversation
          key={active.id}
          chat={active}
          selected={selection.user}
          activate={() => open(active)}
          back={() => select(null)}
          {...{ chats, feed, prefs, refresh, setChats }}
          drafts={drafts.current}
          dial={call?null:dial}
          groupCall={groupCall}
          blocked={!!modal||!!call||!!groupChat}
        />
      ) : (
        <div className="welcome">
          <span className="glass">Choose a conversation</span>
        </div>
      )}
      <Calls {...{chats,call,setCall,close}}/>
      {modal==="calls" && <CallHistory {...{chats,close,dial}}/>}
      {modal==="accounts" && <Accounts close={close}/>}
      {modal==="stories" && <Stories chats={chats} close={close}/>}
      {modal === "secrets" && <Secrets close={close} />}
      {groupChat && <GroupCall chat={groupChat} close={() => setGroupChat(null)} />}
      {modal === "settings" && <Settings {...{ prefs, setPrefs, close, rename }} />}
      {modal === "new" && <NewChat {...{ close, open }} />}
      {alert && (
        <button
          className="banner glass"
          onClick={() => {
            open(alert.chat)
            notify(null)
          }}
        >
          <Avatar chat={alert.chat} />
          <div className="details">
            <strong>{alert.chat.title}</strong>
            {prefs.previews && <small>{alert.text}</small>}
          </div>
        </button>
      )}
    </main>
  )
}
createRoot(document.getElementById("root")).render(<App />)
