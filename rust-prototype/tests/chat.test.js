import { test } from "node:test"
import assert from "node:assert/strict"
import { chromium } from "@playwright/test"
import { preview } from "vite"
import { applyUpdate, receipt, mergeMessages, updateDialogs } from "../ui/state.js"

test("receipts require a selected, focused chat at the newest message", () => {
  const chat = { read_inbox: 5 }
  const items = [{ id: 6 }, { id: 7, outgoing: true }]
  assert.equal(receipt(chat, items, true, true, true, true), 6)
  for (let i = 0; i < 4; i++) {
    const flags = [true, true, true, true]
    flags[i] = false
    assert.equal(receipt(chat, items, ...flags), undefined)
  }
  assert.equal(receipt({ read_inbox: 6 }, items, true, true, true, true), undefined)
})
test("live changes deduplicate pages and scope deletions", () => {
  const items = mergeMessages([{ id: 6 }, { id: 7 }], [{ id: 5 }, { id: 6, text: "edited" }])
  assert.deepEqual(items, [{ id: 5 }, { id: 6, text: "edited" }, { id: 7 }])
  const e = { type: "delete", ids: [5] }
  assert.equal(applyUpdate({ channel: true }, items, e).length, 3)
  assert.equal(applyUpdate({ channel: false }, items, e).length, 2)
  const list = [{ id: "a", top: 7, read_inbox: 5, unread: 2 }]
  const msg = { type: "message", chat: "a", message: { id: 8, text: "new" } }
  const incoming = updateDialogs(list, msg)
  assert.equal(updateDialogs(incoming, msg)[0].unread, 3)
  const ack = { type: "inbox", chat: "a", max: 7, local: true, top: 7, previous: 2, unread: 0 }
  assert.equal(updateDialogs(incoming, ack)[0].unread, 1)
})

test("desktop and mobile chat flows", async (t) => {
  const server = await preview({ preview: { host: "127.0.0.1", port: 0 } })
  t.after(() => server.httpServer.close())
  const browser = await chromium.launch({ channel: process.env.OPAL_TEST_BROWSER || "chrome" })
  t.after(() => browser.close())
  const page = await browser.newPage({ viewport: { width: 1120, height: 740 } })
  page.setDefaultTimeout(5000)
  const errors = []
  page.on("pageerror", (err) => errors.push(err.message))
  await page.addInitScript(() => {
    const stamp = Math.floor(Date.now() / 1000)
    const rows = [
      "Maya Chen",
      "Design studio",
      "Leo Adams",
      "The Weekend",
      "Saved Messages",
      "Elena Park",
      "Northbound",
      "Sam Rivera",
      "Photo club",
      "Alex Lee",
      "The Daily",
    ].map((title, i) => ({
      id: String(i + 1),
      title,
      preview: [
        "See you there!",
        "I updated the landing page",
        "How did it go?",
        "Saturday works",
        "Photo",
        "Coffee tomorrow?",
        "Lake District · trip notes",
        "Sent a file",
        "That light is beautiful",
        "Thank you!",
        "New issue",
      ][i],
      updated_at: stamp - i * 610,
      kind: i === 4 ? "Personal notes" : i % 3 === 1 ? "Group" : "Private chat",
      subtitle: i === 0 ? "@mayac" : "Group",
      top: 5,
      unread: i === 1 ? 4 : i === 5 ? 2 : 0,
      read_inbox: 3,
      read_outbox: 2,
      pinned: i < 2,
    }))
    const msg = (id, text, outgoing = false) => ({
      id,
      text,
      timestamp: stamp - (6 - id) * 70,
      outgoing,
      reactions: [],
    })
    const data = [
      msg(1, "Hey, are you free for a walk this afternoon?"),
      msg(2, "Yes! I was thinking of heading to the lake.", true),
      {
        ...msg(3, "That sounds perfect. Meet at the boathouse?"),
        entities: [{ start: 0, end: 19, kind: "bold" }],
      },
      msg(4, "Sure, let’s aim for 4.", true),
      msg(5, "See you there!"),
    ]
    window.calls = []
    window.__TAURI__ = {
      event: {
        listen: async (name, handler) => {
          window.emit = (payload) => handler({ payload })
          return () => {}
        },
      },
      core: {
        invoke: async (cmd, args) => {
          window.calls.push({ cmd, args })
          if (cmd === "auth_state") return { authorized: true, user_name: "Avery" }
          if (cmd === "list_chats") return rows
          if (cmd === "list_messages") return data
          if (cmd === "privacy") return "Custom"
          if (cmd === "devices") return []
          if (cmd === "contacts") return rows.slice(0, 2)
          if (cmd === "choose_file") return { key: "file", name: "notes.txt", size: 123 }
          if (cmd === "get_media")
            return (
              await fetch(
                "/" +
                  performance
                    .getEntriesByType("resource")
                    .find((r) => r.name.endsWith(".png"))
                    .name.split("/")
                    .slice(-2)
                    .join("/"),
              )
            ).arrayBuffer()
          if (cmd === "send_message") return msg(7, args.text, true)
          if (cmd === "search") return data.filter((m) => m.text.includes(args.query))
          if (!["typing", "subscribe", "mark_read", "forget_file", "update_message"].includes(cmd))
            throw Error(cmd)
        },
      },
    }
  })
  await page.goto(server.resolvedUrls.local[0])
  const button = (name) => page.getByRole("button", { name, exact: true })
  await page.getByText("That sounds perfect.", { exact: false }).waitFor()
  const shot = async (name) => {
    if (process.env.OPAL_SHOTS)
      await page.screenshot({ path: process.env.OPAL_SHOTS + "/" + name + ".png" })
  }
  await page.locator(".fmt-bold").waitFor()
  await page.waitForTimeout(650)
  await shot("chat")
  const count = (cmd) => page.evaluate((cmd) => window.calls.filter((c) => c.cmd === cmd).length, cmd)
  assert.equal(await count("mark_read"), 0)
  await page.locator(".chat").first().click()
  await page.waitForFunction(() => window.calls.some((c) => c.cmd === "mark_read"))
  await page.evaluate(() => window.emit({ type: "read", chat: "1", max: 4 }))
  assert.equal(await page.locator('[aria-label="Read"]').count(), 2)
  await page.evaluate(() =>
    window.emit({
      type: "message",
      chat: "1",
      message: {
        id: 6,
        text: "Live test",
        timestamp: 1700000000,
        reactions: [],
        attachment: { size: 400, mime: "image/png", name: "test.png" },
      },
    }),
  )
  await page.locator(".thumbnail img").waitFor()
  await page.evaluate(() => window.emit({ type: "delete", chat: null, ids: [6] }))
  await page.locator(".thumbnail").waitFor({ state: "detached" })
  await button("Attach file").click()
  await page.getByText("notes.txt", { exact: false }).waitFor()
  await page.locator("textarea").fill("test caption")
  await button("Send message").click()
  await page.getByText("test caption").waitFor()
  assert.equal(await count("send_message"), 1)
  assert.equal(
    await page.evaluate(() => window.calls.find((c) => c.cmd === "send_message").args.attachment),
    "file",
  )
  await page.locator("article").last().click({ button: "right" })
  await page.getByRole("menuitem", { name: "Reply" }).click()
  await page.getByText("Reply · test caption").waitFor()
  await button("Cancel").click()
  await button("Search messages").click()
  await page.getByPlaceholder("Search this conversation").fill("lake")
  await page.waitForFunction(() => document.querySelectorAll("article").length === 1)
  await button("Close search").click()
  await button("Settings").click()
  await page.getByRole("switch", { name: "Compact chats" }).click()
  await page.waitForTimeout(300)
  await shot("settings")
  await button("Privacy & devices").click()
  await page.getByText("Custom rules", { exact: false }).waitFor()
  assert.equal(await count("set_privacy"), 0)
  await page.keyboard.press("Escape")
  await button("Contacts").click()
  await page.waitForFunction(() => document.querySelectorAll(".chat").length === 2)
  await page.setViewportSize({ width: 400, height: 620 })
  await button("Back to chats").click()
  await page.locator(".chat").nth(1).click()
  await page.locator("textarea").waitFor()
  await shot("narrow")
  assert.equal(await page.evaluate(() => document.documentElement.scrollWidth), 400)
  assert.deepEqual(errors, [])
})
