import { slot } from "./accounts"
import { useState, useEffect } from "react"
import {
  Monitor,
  Moon,
  Sun,
  LogOut,
  Smartphone,
  User,
  Palette,
  Bell,
  ShieldCheck,
  HardDrive,
} from "lucide-react"
import { Modal, ErrorNote, invoke } from "./common"
import { Button } from "./components/button"
import { Switch } from "./components/switch"
import { Tabs, TabsList, TabsTrigger } from "./components/tabs"

export const defaults = {
  theme: "dark",
  accent: "blue",
  wallpaper: "Alpine",
  size: 15,
  compact: false,
  glass: true,
  enter: true,
  read: true,
  typing: true,
  images: true,
  previews: true,
  banner: true,
  sound: false,
  clock24: false,
}
function Toggle({ title, description, value, change }) {
  return (
    <label className="pref">
      <span>
        {title}
        <small>{description}</small>
      </span>
      <Switch checked={value} aria-label={title} onCheckedChange={change} />
    </label>
  )
}

function Profile({ rename, close }) {
  const [details, setDetails] = useState(null)
  const [error, setError] = useState("")
  const [busy, setBusy] = useState(false)
  const [confirm, setConfirm] = useState(false)
  useEffect(() => {
    invoke("profile")
      .then(setDetails)
      .catch((e) => setError(String(e)))
  }, [])
  async function save(e) {
    e.preventDefault()
    const fields = Object.fromEntries(new FormData(e.currentTarget))
    setBusy(true)
    try {
      await invoke("edit_profile", fields)
      rename(fields.first)
      close()
    } catch (e) {
      setError(String(e))
    } finally {
      setBusy(false)
    }
  }
  return (
    <>
      <ErrorNote error={error} />
      {details ? (
        <form className="profile" onSubmit={save}>
          {details.username && <h3>@{details.username}</h3>}
          {["first", "last", "about"].map((key, i) => (
            <label key={key}>
              {["First name", "Last name", "Bio"][i]}
              <input
                className="field"
                name={key}
                defaultValue={details[key] || ""}
                required={!i}
                maxLength={i === 2 ? 140 : 64}
              />
            </label>
          ))}
          <Button disabled={busy}>Save profile</Button>
        </form>
      ) : (
        !error && "Loading profile…"
      )}
      {confirm ? (
        <div className="confirm">
          Sign out of Telegram on this device? This window will return to sign-in.
          <Button variant="outline" onClick={() => setConfirm(false)}>
            Cancel
          </Button>
          <Button
            variant="destructive"
            disabled={busy}
            onClick={async () => {
              setBusy(true)
              try {
                await invoke("sign_out")
                localStorage.removeItem("opal-name-"+slot)
                location.reload()
              } catch (e) {
                setError(String(e))
                setBusy(false)
              }
            }}
          >
            Sign out
          </Button>
        </div>
      ) : (
        <Button variant="ghost" className="danger" onClick={() => setConfirm(true)}>
          <LogOut />
          Sign out
        </Button>
      )}
    </>
  )
}

function Privacy() {
  const [name, choose] = useState("phone")
  const [current, set] = useState("")
  const [pending, pick] = useState("")
  const [error, fail] = useState("")
  const [busy, wait] = useState(false)
  useEffect(() => {
    let active = true
    set("")
    pick("")
    fail("")
    invoke("privacy", { name })
      .then((v) => {
        if (active) set(v)
      })
      .catch((e) => {
        if (active) fail(String(e))
      })
    return () => {
      active = false
    }
  }, [name])
  async function save() {
    wait(true)
    fail("")
    try {
      const result = await invoke("set_privacy", { name, previous: current, value: pending })
      set(result)
      pick("")
    } catch (e) {
      fail(String(e))
    } finally {
      wait(false)
    }
  }
  return (
    <>
      <label className="pref">
        Privacy setting
        <select disabled={busy} value={name} onChange={(e) => choose(e.target.value)}>
          {Object.entries({
            phone: "Phone number",
            seen: "Last seen",
            photo: "Profile photos",
            bio: "Bio",
            calls: "Calls",
            invites: "Group invites",
            forwards: "Forwarded messages",
            birthday: "Birthday",
          }).map(([key, title]) => (
            <option key={key} value={key}>
              {title}
            </option>
          ))}
        </select>
      </label>
      {current === "Custom" ? (
        <small>
          Custom rules with exceptions. Edit these in Telegram Desktop to preserve individual choices.
        </small>
      ) : current ? (
        <label className="pref">
          Audience
          <select disabled={busy} value={pending || current} onChange={(e) => pick(e.target.value)}>
            <option>Everybody</option>
            <option>My contacts</option>
            <option>Nobody</option>
          </select>
        </label>
      ) : (
        !error && "Checking Telegram…"
      )}
      {pending && current !== pending && (
        <Button disabled={busy} onClick={save}>
          Apply to Telegram account
        </Button>
      )}
      <ErrorNote error={error} />
    </>
  )
}

function Devices() {
  const [devices, setDevices] = useState()
  const [error, setError] = useState("")
  useEffect(() => {
    invoke("devices")
      .then(setDevices)
      .catch((e) => setError(String(e)))
  }, [])
  return (
    <>
      <h3>Active Telegram sessions</h3>
      <ErrorNote error={error} />
      {!devices && !error && "Loading devices…"}
      {devices?.map((d, i) => (
        <div className="device" key={i}>
          <Smartphone />
          <span>
            {d.app} · {d.model}
            <small>
              {d.current ? "This device" : d.platform + " · " + new Date(d.date * 1000).toLocaleString()}
            </small>
          </span>
        </div>
      ))}
    </>
  )
}

const sections = [
  ["Appearance", Palette],
  ["Account", User],
  ["Notifications", Bell],
  ["Data & storage", HardDrive],
  ["Privacy & devices", ShieldCheck],
]
export function Settings({ prefs, setPrefs, close, rename }) {
  const [section, show] = useState("Appearance")
  const set = (key, v) => setPrefs((old) => ({ ...old, [key]: v }))
  const toggle = (key, title, description) => (
    <Toggle title={title} description={description} value={prefs[key]} change={(v) => set(key, v)} />
  )
  return (
    <Modal title="Settings" close={close} className="settings">
      <div className="settingsGrid">
        <nav>
          {sections.map(([name, Symbol]) => (
            <Button
              key={name}
              variant={name === section ? "secondary" : "ghost"}
              onClick={() => show(name)}
            >
              <Symbol />
              {name}
            </Button>
          ))}
        </nav>
        <section key={section}>
          {section === "Appearance" && (
            <>
              <Tabs value={prefs.theme} onValueChange={(v) => set("theme", v)}>
                <TabsList className="w-full">
                  {[
                    ["light", Sun],
                    ["dark", Moon],
                    ["system", Monitor],
                  ].map(([theme, Icon]) => (
                    <TabsTrigger key={theme} value={theme} className="capitalize">
                      <Icon />
                      {theme}
                    </TabsTrigger>
                  ))}
                </TabsList>
              </Tabs>
              <div className="pref">
                Accent
                <div className="swatches">
                  {["blue", "mint", "violet", "rose", "orange"].map((color) => (
                    <button
                      key={color}
                      aria-label={color}
                      aria-pressed={prefs.accent === color}
                      data-accent={color}
                      onClick={() => set("accent", color)}
                    />
                  ))}
                </div>
              </div>
              <label className="pref">
                Chat background
                <select value={prefs.wallpaper} onChange={(e) => set("wallpaper", e.target.value)}>
                  <option>Alpine</option>
                  <option>Frost</option>
                  <option>Solid</option>
                </select>
              </label>
              <label className="pref">
                Text size · {prefs.size}px
                <input
                  type="range"
                  min="12"
                  max="22"
                  value={prefs.size}
                  onChange={(e) => set("size", Number(e.target.value))}
                />
              </label>
              {toggle("glass", "Translucent panels")}
              {toggle("compact", "Compact chats")}
              {toggle("clock24", "24-hour time")}
              {toggle("enter", "Send with Enter", "When off, use Ctrl or ⌘ + Enter.")}
              <Button variant="outline" onClick={() => setPrefs(defaults)}>
                Restore local defaults
              </Button>
            </>
          )}
          {section === "Account" && <Profile rename={rename} close={close} />}
          {section === "Privacy & devices" && (
            <>
              {toggle(
                "read",
                "Mark chats as read",
                "Send a read receipt at the bottom of a chat you select.",
              )}
              {toggle("typing", "Share typing activity", "Show when you’re writing in a chat.")}
              <Privacy />
              <Devices />
            </>
          )}
          {section === "Notifications" && (
            <>
              {toggle("banner", "In-app alerts", "Show new messages from other unmuted chats.")}
              {toggle("sound", "Message sound", "Play a short tone for incoming alerts.")}
              {toggle("previews", "Message previews", "Include message text in the list and alerts.")}
            </>
          )}
          {section === "Data & storage" && (
            <>
              {toggle(
                "images",
                "Download images automatically",
                "Visible images up to 5 MB. Spoilers stay hidden until opened.",
              )}
              <p>
                Audio and video load when selected. Inline previews are limited to 32 MB. Larger files use
                Save as.
              </p>
              <p>
                Chat photos and drafts stay in memory until the window reloads. Telegram stores your
                session in a local SQLite file without app-level encryption.
              </p>
            </>
          )}
        </section>
      </div>
    </Modal>
  )
}
