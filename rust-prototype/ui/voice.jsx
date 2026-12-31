import {useEffect, useRef, useState} from "react"
import Recorder from "opus-recorder"
import encoderPath from "opus-recorder/dist/encoderWorker.min.js?url"
import { Mic, Pause, Play, Square, Trash2, ArrowUp } from "lucide-react"
import { Modal,Icon,ErrorNote,invoke } from "./common"
import { Button } from "./components/button"

export function Voice({chat,reply,silent,close,sent}) {
  const rec=useRef()
  const [state,set]=useState("idle")
  const [recording,review]=useState(null)
  const [error,fail]=useState("")
  const [seconds,tick]=useState(0)
  const alive=useRef(true)
  useEffect(()=>()=>{alive.current=false;rec.current?.close()},[])
  useEffect(()=>()=>{if(recording)URL.revokeObjectURL(recording.url)},[recording])
  useEffect(()=>{
    if(state!=="recording")return
    const timer=setInterval(()=>tick(n=>n+1),1000)
    return ()=>clearInterval(timer)
  },[state])
  useEffect(()=>{if(seconds>=3600 && state==="recording")stop()},[seconds,state])
  async function start(){
    fail("");set("starting");tick(0)
    try{
      const r=new Recorder({encoderPath,encoderApplication:2048,encoderBitRate:32000,numberOfChannels:1})
      rec.current=r
      r.ondataavailable=data=>{
        if(!alive.current)return
        const bytes=new Uint8Array(data)
        review({bytes,url:URL.createObjectURL(new Blob([bytes],{type:"audio/ogg"})),duration:Math.max(1,Math.round(r.encodedSamplePosition/48000))})
        set("review")
      }
      await r.start()
      if(!alive.current){r.close();return}
      set("recording")
    }catch(e){rec.current?.close();fail(String(e));set("idle")}
  }
  async function stop(){
    set("encoding")
    try{await rec.current.stop()}catch(e){fail(String(e));set("idle")}
    finally{rec.current?.close();rec.current=null}
  }
  async function send(){
    set("sending");fail("")
    try{
      const m=await invoke("send_voice",recording.bytes,{headers:{"x-chat":chat.id,"x-reply":String(reply?.id||""),"x-duration":String(recording.duration||seconds||1),"x-silent":String(!!silent)}})
      sent(m)
    }catch(e){fail(String(e));set("review")}
  }
  return <Modal title="Voice message" close={()=>{if(state!=="sending")close()}}>
    <p>To {chat.title}{silent?" · Silent":""}</p>
    <ErrorNote error={error}/>
    <div className="voice">
      {state==="idle" && <Button onClick={start}><Mic/>Start recording</Button>}
      {state==="starting" && "Waiting for microphone…"}
      {["recording","paused"].includes(state) && <>
        <strong>{state==="paused"?"Paused":"Recording"} · {Math.floor(seconds/60)}:{String(seconds%60).padStart(2,"0")}</strong>
        <Icon title={state==="paused"?"Resume":"Pause"} onClick={()=>{if(state==="paused"){rec.current.resume();set("recording")}else{rec.current.pause();set("paused")}}}>{state==="paused"?<Play/>:<Pause/>}</Icon>
        <Button onClick={stop}><Square/>Stop</Button>
      </>}
      {state==="encoding" && "Preparing preview…"}
      {recording && <>
        <audio controls src={recording.url}/>
        <Icon title="Discard recording" disabled={state==="sending"} onClick={()=>{review(null);set("idle");fail("")}}><Trash2/></Icon>
        <Button disabled={state==="sending"} onClick={send}><ArrowUp/>{state==="sending"?"Sending…":"Send voice message"}</Button>
      </>}
    </div>
  </Modal>
}
