import { useEffect, useState, useRef } from "react"
import { Bookmark, X } from "lucide-react"
import { Button } from "./components/button"
import { Dialog, DialogContent, DialogTitle } from "./components/dialog"
import logo from "./opal.png"

export const { invoke } = window.__TAURI__.core
export const { listen } = window.__TAURI__.event
export const clock = (stamp, military) =>
  new Date(stamp * 1000).toLocaleTimeString([], {
    hour: "2-digit",
    minute: "2-digit",
    hour12: military ? false : undefined,
  })
export const day = (stamp) => new Date(stamp * 1000).toDateString()
export const today = () => new Date().toDateString()
export { preview } from "./state"
export const bytes = (size) =>
  !size ? "" : size >= 1048576 ? (size / 1048576).toFixed(1) + " MB" : Math.ceil(size / 1024) + " KB"

export function Icon({ title, children, ...props }) {
  return (
    <Button
      type="button"
      variant="ghost"
      size="icon"
      title={title}
      aria-label={title}
      className="icon"
      {...props}
    >
      {children}
    </Button>
  )
}
export function Modal({ title, close, children, className }) {
  return (
    <Dialog open onOpenChange={(open) => !open && close()}>
      <DialogContent aria-describedby={undefined} className={className}>
        <DialogTitle>{title}</DialogTitle>
        {children}
      </DialogContent>
    </Dialog>
  )
}
export function ErrorNote({ error, clear }) {
  return (
    error && (
      <div className="error" role="alert">
        {String(error)}
        {clear && (
          <Icon title="Dismiss" onClick={clear}>
            <X />
          </Icon>
        )}
      </div>
    )
  )
}

let running = 0
const queue = []
function startNext() {
  if (!queue.length || running >= 4) return
  running++
  queue
    .shift()()
    .finally(() => {
      running--
      startNext()
    })
}
const photos = new Map()
export function useVisible(ref, enabled) {
  const [visible, show] = useState(false)
  useEffect(() => {
    if (!ref.current || visible || !enabled) return
    const observer = new IntersectionObserver(
      ([entry]) => {
        if (entry.isIntersecting) show(true)
      },
      { rootMargin: "80px" },
    )
    observer.observe(ref.current)
    return () => observer.disconnect()
  }, [enabled, visible])
  return visible
}

export function Avatar({ chat }) {
  const ref = useRef()
  const saved = chat.kind === "Personal notes"
  const key = !saved && chat.photo
  const visible = useVisible(ref, !!key)
  const [src, setSrc] = useState()
  useEffect(() => {
    if (!key || !visible) return
    let active = true
    queue.push(async () => {
      if (!active) return
      if (!photos.has(key)) {
        photos.set(
          key,
          invoke("get_avatar", { key })
            .then((data) => URL.createObjectURL(new Blob([data], { type: "image/jpeg" })))
            .catch(() => null),
        )
      }
      const url = await photos.get(key)
      if (active && url) setSrc({ key, url })
    })
    startNext()
    return () => {
      active = false
    }
  }, [key, visible])
  const letters = chat.title
    .trim()
    .split(/\s+/)
    .slice(0, 2)
    .map((s) => [...s][0])
    .join("")
    .toUpperCase()
  return (
    <span
      ref={ref}
      className="avatar"
      style={{
        "--h": saved ? 212 : [...chat.id].reduce((a, b) => (a * 31 + b.charCodeAt(0) * 97) % 360, 0),
      }}
    >
      {saved ? <Bookmark /> : src && src.key === key ? <img alt="" src={src.url} /> : letters}
    </span>
  )
}

const prompts = {
  phone: ["Sign in to Telegram", "Phone number with country code", "tel"],
  code: ["Check Telegram", "Login code", "text"],
  password: ["Two-step verification", "Telegram password", "password"],
  configuration: ["Configuration required", "Set TG_ID and TG_HASH and restart Opal."],
  retry: ["Couldn’t open Telegram", "Check your connection."],
  loading: ["Opening Opal", "Checking your session…"],
}
export function Login({ ready }) {
  const [step, setStep] = useState("loading")
  const [error, setError] = useState("")
  const [busy, setBusy] = useState(false)
  const [title, label, type] = prompts[step]
  async function submit(e) {
    e?.preventDefault()
    const input = e?.currentTarget.elements.credential?.value
    setBusy(true)
    setError("")
    try {
      if (step === "phone") {
        await invoke("request_login_code", { phone: input.trim() })
        setStep("code")
        return
      }
      const state =
        step === "password"
          ? await invoke("submit_password", { password: input })
          : step === "code"
            ? await invoke("submit_login_code", { code: input.trim() })
            : await invoke("auth_state")
      if (state.authorized) ready(state.user_name || "Telegram")
      else setStep(state.stage)
    } catch (err) {
      setError(String(err))
      if (step === "loading") setStep("retry")
    } finally {
      setBusy(false)
    }
  }
  useEffect(() => {
    submit()
  }, [])
  return (
    <form onSubmit={submit} className="login glass">
      <img src={logo} width="68" alt="Opal" />
      <h1>{title}</h1>
      {type ? (
        <input
          className="field"
          key={step}
          name="credential"
          autoFocus
          required
          placeholder={label}
          type={type}
          autoComplete={step === "code" ? "one-time-code" : "off"}
        />
      ) : (
        <p>{label}</p>
      )}
      <ErrorNote error={error} />
      {(type || step === "retry") && <Button disabled={busy}>{busy ? "Connecting…" : "Continue"}</Button>}
      {["password", "code"].includes(step) && (
        <Button
          type="button"
          variant="ghost"
          disabled={busy}
          onClick={() => {
            setStep("phone")
            setError("")
          }}
        >
          Change phone number
        </Button>
      )}
    </form>
  )
}
