import {useEffect,useRef,useState} from "react"
import { ChevronLeft,ChevronRight,Heart,Pause,Play,Plus,Trash2 } from "lucide-react"
import { Avatar,Icon,ErrorNote,invoke,Modal,listen } from "./common"
import { Button } from "./components/button"

function Publish({back,done}){
  const [file,choose]=useState()
  const [ready,setReady]=useState(null)
  const [audience,setAudience]=useState("Contacts")
  const [caption,write]=useState("")
  const [error,fail]=useState("")
  const [busy,wait]=useState(false)
  useEffect(()=>()=>{if(file){URL.revokeObjectURL(file.url);invoke("forget_file",{key:file.key})}},[file])
  async function pick(){
    fail("")
    try{
      const f=await invoke("choose_file")
      if(!f)return
      if(!/\.(jpe?g|png|mp4)$/i.test(f.name)||f.size>64*1024*1024){
        await invoke("forget_file",{key:f.key})
        throw Error("Choose a JPEG, PNG, or MP4 up to 64 MiB.")
      }
      const video=/\.mp4$/i.test(f.name)
      const bytes=await invoke("story_preview",{key:f.key})
      setReady(null)
      choose({...f,video,url:URL.createObjectURL(new Blob([bytes],{type:video?"video/mp4":/\.png$/i.test(f.name)?"image/png":"image/jpeg"}))})
    }catch(e){fail(String(e))}
  }
  async function post(){
    wait(true)
    try{await invoke("post_story",{key:file.key,audience,caption,video:ready.video||null});done()}
    catch(e){fail(String(e));wait(false)}
  }
  return <Modal title="New story" close={()=>{if(!busy)back()}}>
    <Button disabled={busy} variant="outline" onClick={pick}>{file?file.name:"Choose photo or video"}</Button>
    {file && <div className="preview" key={file.key}>
      {file.video?<video controls src={file.url} onLoadedMetadata={e=>{
        const {videoWidth,videoHeight,duration}=e.currentTarget
        if(!videoWidth||!videoHeight||!duration||duration>60){fail("Choose an MP4 clip of up to 60 seconds.");return}
        setReady({video:[videoWidth,videoHeight,Math.ceil(duration*1000)]})
      }} onError={()=>fail("This video cannot be played.")}/>:<img alt="Story preview" src={file.url} onLoad={()=>setReady({})} onError={()=>fail("This image cannot be opened.")}/>}
    </div>}
    <input className="field" maxLength={200} placeholder="Caption" disabled={busy} value={caption} onChange={e=>write(e.target.value)}/>
    <label className="pref">Who can see it?<select value={audience} disabled={busy} onChange={e=>setAudience(e.target.value)}>
      <option>Contacts</option><option>Close friends</option><option>Everybody</option>
    </select></label>
    <ErrorNote error={error}/>
    <Button disabled={!ready||busy} onClick={post}>{busy?"Posting…":"Post for 24 hours"}</Button>
  </Modal>
}

function Viewer({owner,index,go,back,seen,refresh}){
  const [media,setMedia]=useState()
  const [error,fail]=useState("")
  const [playing,setPlaying]=useState(true)
  const [started,start]=useState(false)
  const [remove,confirm]=useState(false)
  const [elapsed,progress]=useState(0)
  const viewed=useRef(false),video=useRef()
  const chatId=owner.id,id=owner.ids[index]
  const action=action=>invoke("story_action",{chatId,id,action})
  useEffect(()=>{
    let active=true,url
    invoke("story_media",{chatId,id}).then(data=>{
      if(!active)return
      const bytes=new Uint8Array(data), pos=bytes.indexOf(10)
      const meta=JSON.parse(new TextDecoder().decode(bytes.subarray(0,pos)))
      url=URL.createObjectURL(new Blob([bytes.subarray(pos+1)],{type:meta.mime}))
      setMedia({...meta,url})
    }).catch(e=>fail(String(e)))
    return ()=>{active=false;if(url)URL.revokeObjectURL(url)}
  },[chatId,id])
  function visible(){
    start(true)
    if(!media.mine && !viewed.current && !document.hidden){
      viewed.current=true
      action("seen").then(()=>seen(id)).catch(e=>fail(String(e)))
    }
  }
  const photo=media?.mime==="image/jpeg"
  useEffect(()=>{
    if(!started||!playing||!photo)return
    const timer=setInterval(()=>progress(n=>n+1),100)
    return ()=>clearInterval(timer)
  },[started,playing,photo])
  useEffect(()=>{if(elapsed>=70)go(1)},[elapsed])
  useEffect(()=>{
    function pause(){if(document.hidden){setPlaying(false);video.current?.pause()}}
    const key=e=>{if(e.key==="ArrowRight")go(1);if(e.key==="ArrowLeft")go(-1)}
    document.addEventListener("visibilitychange",pause)
    window.addEventListener("keydown",key)
    return ()=>{document.removeEventListener("visibilitychange",pause);window.removeEventListener("keydown",key)}
  },[go])
  return <Modal title={owner.title} close={back} className="storyViewer">
    <div className="segments">{owner.ids.map((v,i)=><i key={v} style={{"--progress":i<index?"100%":i>index?"0%":elapsed/70*100+"%"}}/>)}</div>
    <ErrorNote error={error}/>
    <div className="storyBody" onContextMenu={e=>e.preventDefault()}>
      {!media?!error && "Loading story…":photo?<img alt="Story" draggable={false} onLoad={visible} src={media.url}/>:
      <video ref={video} controls autoPlay controlsList="nodownload" src={media.url} onPlaying={visible} onEnded={()=>go(1)}
        onError={()=>fail("This video format is unavailable.")} onTimeUpdate={e=>{const v=e.currentTarget;if(v.duration)progress(Math.min(69,70*v.currentTime/v.duration))}}/>}
    </div>
    {media?.caption && <p>{media.caption}</p>}
    <div className="storyTools">
      <Icon title="Previous story" onClick={()=>go(-1)}><ChevronLeft/></Icon>
      {photo && <Icon title={playing?"Pause":"Play"} onClick={()=>setPlaying(!playing)}>{playing?<Pause/>:<Play/>}</Icon>}
      <span>{index+1} / {owner.ids.length}</span>
      {media && !media.mine && <Icon title={media.liked?"Remove reaction":"Like story"} onClick={async()=>{
        try{await action(media.liked?"unlike":"like");setMedia({...media,liked:!media.liked})}catch(e){fail(String(e))}
      }}><Heart fill={media.liked?"currentColor":"none"}/></Icon>}
      {media?.mine && (remove?<Button variant="destructive" onClick={()=>action("delete").then(refresh).catch(e=>fail(String(e)))}>Confirm delete</Button>:
        <Icon title="Delete story" onClick={()=>{confirm(true);setPlaying(false);video.current?.pause()}}><Trash2/></Icon>)}
      <Icon title="Next story" onClick={()=>go(1)}><ChevronRight/></Icon>
    </div>
  </Modal>
}

export function Stories({chats,close}){
  const [owners,list]=useState([]),[next,more]=useState(null),[where,select]=useState(null)
  const [error,fail]=useState(""),[busy,wait]=useState(true)
  async function load(state=null){
    wait(true);fail("")
    try{
      const page=await invoke("stories",{state})
      list(old=>state?[...old,...page.rows]:page.rows)
      more(page.next)
    }catch(e){fail(String(e))}finally{wait(false)}
  }
  useEffect(()=>{
    load()
    const stop=listen("stories-changed",()=>load())
    return ()=>{stop.then(f=>f())}
  },[])
  const back=()=>select(null)
  const refresh=()=>{back();load()}
  if(where==="publish")return <Publish back={back} done={refresh}/>
  if(where){
    const {owner,index}=where
    function go(step){
      const i=index+step
      if(i<0||i>=owner.ids.length){back();return}
      select({owner,index:i})
    }
    return <Viewer {...{owner,index,go,back,refresh}} key={owner.id+"/"+index}
      seen={id=>list(rows=>rows.map(r=>r.id===owner.id?{...r,read:Math.max(r.read,id)}:r))}/>
  }
  return <Modal title="Stories" close={close}>
    <Button onClick={()=>select("publish")}><Plus/>New story</Button>
    <ErrorNote error={error}/>
    <nav className="destinations">
      {owners.map(o=><button className="chat" key={o.id} data-new={o.ids.at(-1)>o.read}
        onClick={()=>select({owner:o,index:Math.max(0,o.ids.findIndex(id=>id>o.read))})}>
        <Avatar chat={chats.find(c=>c.id===o.id)||o}/>
        <div className="details"><strong>{o.title}</strong><small>{o.ids.length} {o.ids.length===1?"story":"stories"}</small></div>
        <ChevronRight/>
      </button>)}
      {busy?"Loading stories…":!error&&!owners.length?"No active stories":next && <Button onClick={()=>load(next)}>More stories</Button>}
    </nav>
  </Modal>
}
