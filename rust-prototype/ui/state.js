export const preview = (m) =>
  m?.entities?.some((e) => e.kind === "spoiler") ? "Spoiler" : m?.text || m?.attachment?.name || ""

export function mergeMessages(old, incoming) {
  const byId = new Map(old.map((m) => [m.id, m]))
  for (const m of incoming) byId.set(m.id, m)
  return Array.from(byId.values()).sort((a, b) => a.id - b.id)
}

export function applyUpdate(chat, items, event) {
  if (event.type === "delete" && (event.chat ? event.chat === chat.id : !chat.channel))
    return items.filter((m) => !event.ids.includes(m.id))
  if (chat.id !== event.chat) return items
  if (event.type === "message") return mergeMessages(items, [event.message])
  if (event.type === "edit") return items.map((m) => (m.id === event.message.id ? event.message : m))
  if (event.type === "reaction")
    return items.map((m) => (m.id === event.id ? { ...m, reactions: event.reactions } : m))
  return items
}

export function receipt(chat, items, focused, bottom, selected, enabled) {
  if (!focused || !bottom || !selected || !enabled) return
  const incoming = items.findLast((m) => !m.outgoing)
  if (incoming && incoming.id > chat.read_inbox) return incoming.id
}

export function updateDialogs(list, e) {
  const index = list.findIndex((c) => c.id === e.chat)
  if (index < 0) return list
  const c = list[index]
  const copy = list.slice()
  if (e.type === "read") copy[index] = { ...c, read_outbox: Math.max(c.read_outbox, e.max) }
  if (e.type === "inbox" && e.max >= c.read_inbox) {
    const newer = e.local && c.top > e.top
    copy[index] = {
      ...c,
      read_inbox: e.max,
      unread: newer ? Math.max(0, c.unread - e.previous) : e.unread,
    }
  }
  const m = e.message
  if (e.type === "message" && m.id > c.top) {
    const next = {
      ...c,
      top: m.id,
      preview: preview(m),
      updated_at: m.timestamp,
      unread: c.unread + Number(!m.outgoing && m.id > c.read_inbox),
    }
    copy.splice(index, 1)
    copy.splice(c.pinned ? index : copy.filter((c) => c.pinned).length, 0, next)
  }
  if (e.type === "edit" && c.top === m.id) copy[index] = { ...c, preview: preview(m) }
  return copy
}
