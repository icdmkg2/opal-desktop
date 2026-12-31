import { useEffect, useState, useRef } from "react"
import { Download, FileText, Play, EyeOff, Image, LoaderCircle } from "lucide-react"
import { bytes, Icon, Modal, useVisible, invoke } from "./common"

export function Media({ msg, chatId, auto }) {
  const { name, size, mime, spoiler } = msg.attachment
  const image = /^image\/(jpeg|png|webp|gif|avif)$/i.test(mime)
  const video = /^video\/(mp4|webm|quicktime)$/i.test(mime)
  const audio = /^audio\//i.test(mime)
  const inline = (image || video || audio) && size <= 32 * 1024 * 1024
  const ref = useRef()
  const visible = useVisible(ref, auto && image && !spoiler && size > 0 && size <= 5 * 1024 * 1024)
  const [requested, request] = useState(false)
  const [url, setUrl] = useState("")
  const [zoom, setZoom] = useState(false)
  const [error, setError] = useState("")
  const [saving, setSaving] = useState(false)
  const load = requested || visible
  const id = msg.id
  useEffect(() => {
    if (!load) return
    let active = true,
      src
    setError("")
    invoke("get_media", { chatId, id, save: false })
      .then((data) => {
        if (!active) return
        src = URL.createObjectURL(new Blob([data], { type: mime }))
        setUrl(src)
      })
      .catch((e) => setError(String(e)))
    return () => {
      active = false
      if (src) URL.revokeObjectURL(src)
    }
  }, [chatId, id, load, mime])
  const save = async () => {
    setSaving(true)
    try {
      await invoke("get_media", { chatId, id, save: true })
    } catch (e) {
      setError(String(e))
    } finally {
      setSaving(false)
    }
  }
  const failed = () => setError("Preview unavailable for this format.")
  const Symbol = spoiler ? EyeOff : !inline ? FileText : image ? Image : Play
  return (
    <div className="attachment" ref={ref}>
      {url && !error ? (
        <>
          {image && (
            <button className="thumbnail" onClick={() => setZoom(true)}>
              <img src={url} alt={name} draggable={!msg.protected} onError={failed} />
            </button>
          )}
          {video && <video controls playsInline src={url} controlsList="nodownload" onError={failed} />}
          {audio && <audio controls src={url} controlsList="nodownload" onError={failed} />}
          {zoom && (
            <Modal className="viewer" title={name} close={() => setZoom(false)}>
              <img
                src={url}
                alt={name}
                draggable={!msg.protected}
                onContextMenu={(e) => msg.protected && e.preventDefault()}
              />
            </Modal>
          )}
        </>
      ) : (
        <button
          className="file"
          disabled={inline ? load : msg.protected || saving}
          onClick={inline ? () => request(true) : save}
        >
          {load && !error ? <LoaderCircle className="animate-spin" /> : <Symbol />}
          <span>
            {!load && spoiler ? "Reveal spoiler" : name}
            <small>{error || bytes(size)}</small>
          </span>
        </button>
      )}
      {!msg.protected && (
        <Icon title="Save as" disabled={saving} className="save" onClick={save}>
          {saving ? <LoaderCircle className="animate-spin" /> : <Download />}
        </Icon>
      )}
    </div>
  )
}
