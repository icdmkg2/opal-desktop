import { useEffect, useState } from "react"
import { Sticker } from "lucide-react"
import { Button } from "./components/button"
import { ErrorNote, Modal, invoke } from "./common"

export function StickerPicker({ chat, close, sent }) {
  const [sets, setSets] = useState([])
  const [stickers, setStickers] = useState([])
  const [error, setError] = useState("")
  useEffect(() => {
    invoke("sticker_sets").then(setSets).catch((e) => setError(String(e)))
  }, [])
  async function open(set) {
    try {
      setStickers(await invoke("sticker_set", { setId: set.id, accessHash: set.access_hash }))
    } catch (e) {
      setError(String(e))
    }
  }
  async function send(sticker) {
    try {
      await invoke("send_sticker", { chatId: chat.id, stickerId: sticker.key })
      sent?.()
      close()
    } catch (e) {
      setError(String(e))
    }
  }
  return (
    <Modal title="Stickers" close={close}>
      <ErrorNote error={error} clear={() => setError("")} />
      {!stickers.length ? (
        <nav className="stickerSets">
          {sets.map((set) => (
            <button className="stickerSet" key={set.id} onClick={() => open(set)}>
              <Sticker />
              <span>{set.title}</span>
              <small>{set.count}</small>
            </button>
          ))}
        </nav>
      ) : (
        <div className="stickerGrid">
          {stickers.map((sticker) => (
            <Button key={sticker.key} variant="ghost" className="sticker" onClick={() => send(sticker)}>
              {sticker.emoji || "🙂"}
            </Button>
          ))}
        </div>
      )}
    </Modal>
  )
}
