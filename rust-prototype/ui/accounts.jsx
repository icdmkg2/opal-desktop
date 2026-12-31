import { useState } from "react"
import { Plus, Check, ArrowUpRight } from "lucide-react"
import { Modal, ErrorNote, invoke } from "./common"

export const slot=window.__TAURI__.webviewWindow?.getCurrentWebviewWindow().label || "main"
export const preferenceKey=slot==="main"?"opal-settings":"opal-settings-"+slot
const slots=["main","account-2","account-3","account-4","account-5"]
export function Accounts({close}){
  const [error,fail]=useState("")
  const [busy,wait]=useState(false)
  async function open(key){
    wait(true)
    try{await invoke("open_account",{slot:key});close()}
    catch(e){fail(String(e));wait(false)}
  }
  const available=slots.find(k=>!localStorage.getItem("opal-name-"+k) && k!==slot)
  return <Modal title="Your accounts" close={close}>
    <ErrorNote error={error}/>
    {slots.map((key,i)=>{
      const name=localStorage.getItem("opal-name-"+key)
      if(!name && key!==slot && key!==available)return null
      return <button className="chat" key={key} disabled={busy||key===slot} onClick={()=>open(key)}>
        <span className="avatar" style={{"--h":190+33*i}}>{name?[...name][0]:<Plus/>}</span>
        <div className="details"><strong>{name||"Add account"}</strong><small>{key===slot?"Current window":"Account "+(i+1)+" · Open in a separate window"}</small></div>
        {key===slot?<Check/>:<ArrowUpRight/>}
      </button>
    })}
  </Modal>
}
