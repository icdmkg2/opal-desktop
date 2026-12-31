import { useEffect, useState } from "react"
import { Camera, Mic, MicOff, PhoneOff, Video } from "lucide-react"
import { Button } from "./components/button"
import { ErrorNote, Modal, invoke, listen } from "./common"

export function GroupCall({ chat, close }) {
  const [info, setInfo] = useState(null)
  const [stage, setStage] = useState("")
  const [video, setVideo] = useState(false)
  const [muted, setMuted] = useState(false)
  const [error, setError] = useState("")
  useEffect(() => {
    invoke("group_call_info", { chatId: chat.id }).then(setInfo).catch((e) => setError(String(e)))
    const stop = listen("group-call", ({ payload }) => {
      if (payload.stage) setStage(payload.stage)
      if (payload.error) setError(payload.error)
      if (payload.stage === "ended") setMuted(false)
      if (payload.muted !== undefined) setMuted(payload.muted)
    })
    return () => { stop.then((off) => off()) }
  }, [])
  const active = stage === "connecting" || stage === "connected"
  async function control(action) {
    setError("")
    const starting = action === "join" || action === "start"
    if (starting) setStage("connecting")
    try {
      await invoke("group_call", { action, chatId: chat.id, video })
      if (action === "leave") close()
    } catch (e) {
      if (starting) setStage("")
      setError(String(e))
    }
  }
  return (
    <Modal title={`Group call · ${chat.title}`} close={() => active ? control("leave") : close()}>
      <div className="callStage glass">
        <Video />
        <strong>{stage || (!info ? "Checking call…" : info.call ? "Call ready" : "No active call")}</strong>
        {info?.participants > 0 && <small>{info.participants} participants</small>}
      </div>
      {!active && <label className="check">
        <input type="checkbox" checked={video} onChange={(e) => setVideo(e.target.checked)} />
        Share camera · incoming video is unavailable
      </label>}
      <ErrorNote error={error} clear={() => setError("")} />
      {!active ? (
        <div className="buttonRow">
          <Button disabled={!info} onClick={() => control(info?.call ? "join" : "start")}>
            <Camera />
            {info?.call ? "Join call" : "Start call"}
          </Button>
        </div>
      ) : (
        <div className="buttonRow">
          <Button variant={muted ? "default" : "secondary"} onClick={() => control(muted ? "unmute" : "mute")}>
            {muted ? <MicOff /> : <Mic />}
            {muted ? "Unmute" : "Mute"}
          </Button>
          <Button variant="destructive" onClick={() => control("leave")}>
            <PhoneOff />
            Leave
          </Button>
        </div>
      )}
    </Modal>
  )
}
