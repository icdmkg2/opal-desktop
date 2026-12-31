import { useEffect, useState } from "react"
import { ErrorNote, Modal, invoke, listen } from "./common"

export function Secrets({ close }) {
  const [rows, setRows] = useState([])
  const [error, setError] = useState("")
  useEffect(() => {
    const load = () => invoke("secret_chats").then(setRows).catch((e) => setError(String(e)))
    const stop = listen("secret-chat", load)
    load()
    return () => { stop.then((off) => off()) }
  }, [])
  return (
    <Modal title="Secret chat requests" close={close}>
      <p>Opal only shows requests received while this window is open. Accepting requests and encrypted messaging are still in development.</p>
      <ErrorNote error={error} clear={() => setError("")} />
      {rows.length === 0 && !error && <small>No new requests</small>}
      {rows.map((row) => <p key={row.id}>Request from Telegram user {row.user_id}</p>)}
    </Modal>
  )
}
