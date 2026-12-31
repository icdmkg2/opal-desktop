import { useState } from "react"
import { Modal, invoke, ErrorNote } from "./common"
import { Button } from "./components/button"

export function Link({ to, children }) {
  const [open, show] = useState(false)
  const [error, fail] = useState("")
  let url
  try {
    url = new URL(to.includes(":") ? to : "https://" + to)
  } catch {
    return children
  }
  if (!["https:", "http:"].includes(url.protocol) || url.username || url.password) return children
  return (
    <>
      <button className="url" onClick={() => show(true)}>
        {children}
      </button>
      {open && (
        <Modal title="Open in browser?" close={() => show(false)}>
          <p className="address" dir="ltr">
            {url.href}
          </p>
          <ErrorNote error={error} />
          <Button
            onClick={() =>
              invoke("plugin:opener|open_url", { url: url.href })
                .then(() => show(false))
                .catch((e) => fail(String(e)))
            }
          >
            Open link
          </Button>
        </Modal>
      )}
    </>
  )
}
export function MessageText({ message }) {
  const [shown, reveal] = useState(false)
  const { text, entities = [] } = message
  if (!entities.length) return text
  const spans = entities.filter((e) => e.start >= 0 && e.end > e.start && e.end <= text.length)
  const stops = [...new Set([0, text.length, ...spans.flatMap((e) => [e.start, e.end])])].sort(
    (a, b) => a - b,
  )
  return stops.slice(1).map((end, i) => {
    const start = stops[i]
    const slice = text.slice(start, end)
    const formats = spans.filter((e) => e.start <= start && e.end >= end)
    if (!shown && formats.some((e) => e.kind === "spoiler"))
      return (
        <button key={i} className="spoiler" onClick={() => reveal(true)}>
          Reveal spoiler
        </button>
      )
    const link = formats.find((e) => e.kind === "link")
    return (
      <span key={i} className={formats.map((e) => "fmt-" + e.kind).join(" ")}>
        {link ? <Link to={link.url || text.slice(link.start, link.end)}>{slice}</Link> : slice}
      </span>
    )
  })
}
