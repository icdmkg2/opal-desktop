import {useState,useEffect} from "react"
import { Mic,MicOff,Phone,PhoneOff,PhoneIncoming,PhoneOutgoing } from "lucide-react"
import {Button} from "./components/button"
import {Avatar,Icon,Modal,ErrorNote,invoke,listen} from "./common"

export function CallHistory({chats,close,dial}){
  const [rows,list]=useState(),[error,fail]=useState("")
  useEffect(()=>{invoke("call_history").then(list).catch(e=>fail(String(e)))},[])
  return <Modal title="Recent calls" close={close}>
    <ErrorNote error={error}/>
    <nav className="destinations">
      {!rows&&!error?"Loading calls…":!rows?.length&&!error?"No recent calls":rows?.map((r,i)=>
        <button key={i} className="chat" onClick={()=>dial(r)}>
          <Avatar chat={chats.find(c=>c.id===r.id)||r}/>
          <div className="details"><strong>{r.title}</strong><small>{r.text} · {new Date(r.date*1000).toLocaleDateString()}</small></div>
          {r.text.startsWith("Outgoing")?<PhoneOutgoing/>:<PhoneIncoming/>}
        </button>)}
    </nav>
  </Modal>
}

const labels={dialing:"Starting…",waiting:"Calling…",ringing:"Ringing…",incoming:"Incoming voice call",connecting:"Connecting…",connected:"Connected",ending:"Ending…"}
export function Calls({chats,call,setCall,close}){
  const [seconds,tick]=useState(0)
  useEffect(()=>{
    const stop=listen("call",({payload})=>{
      if(payload.stage==="incoming")close()
      if(payload.stage==="ended")return setCall(null)
      setCall(old=>({...old,...payload}))
    })
    return ()=>{stop.then(f=>f())}
  },[])
  useEffect(()=>{
    if(call?.stage!=="connected"){tick(0);return}
    const timer=setInterval(()=>tick(s=>s+1),1000)
    return ()=>clearInterval(timer)
  },[call?.stage])
  if(!call)return null
  const chat=chats.find(c=>c.id===call.user) || {id:call.user||"0",title:call.title||"Telegram user "+(call.user||"")}
  async function control(action){
    try{
      if(action==="start"||action==="answer"||action==="hangup")setCall(old=>({...old,stage:action==="hangup"?"ending":"connecting"}))
      await invoke("call_control",{action,chatId:chat.id})
    }catch(e){setCall({stage:"error",error:String(e)})}
  }
  if(call.stage==="confirm")return <Modal title="Start voice call?" close={()=>setCall(null)}>
    <div className="voice"><Avatar chat={chat}/><strong>{chat.title}</strong></div>
    <Button onClick={()=>control("start")}><Phone/>Start call</Button>
  </Modal>
  if(call.stage==="error")return <Modal title="Call unavailable" close={()=>setCall(null)}><ErrorNote error={call.error}/></Modal>
  return <section className="callBar glass" aria-live="polite">
    <Avatar chat={chat}/>
    <div className="details"><strong>{chat.title}</strong><small>{labels[call.stage]} {call.stage==="connected" && Math.floor(seconds/60)+":"+String(seconds%60).padStart(2,"0")}</small></div>
    {call.stage==="incoming" && <Icon title="Answer" className="answer" onClick={()=>control("answer")}><Phone/></Icon>}
    {call.stage==="connected" && <Icon title={call.muted?"Unmute microphone":"Mute microphone"} onClick={()=>control(call.muted?"unmute":"mute")}>{call.muted?<MicOff/>:<Mic/>}</Icon>}
    <Icon title={call.stage==="incoming"?"Decline":"Hang up"} disabled={call.stage==="ending"} className="hangup" onClick={()=>control("hangup")}><PhoneOff/></Icon>
  </section>
}
