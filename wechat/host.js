// WXWebAssembly loads the packaged file by path, without fetch or a DOM.
const createSoluna=require("./soluna.js")
module.exports=async function start(options) {
  const screen=wx.createCanvas()
  const info=wx.getWindowInfo ? wx.getWindowInfo() : wx.getSystemInfoSync()
  const dpi=Math.min(2,info.pixelRatio||1)
  const capsule=wx.getMenuButtonBoundingClientRect()
  const top=Math.ceil((capsule.bottom+4)*dpi)
  const bottom=Math.round((info.safeArea ? info.safeArea.bottom : info.windowHeight)*dpi)
  const width=screen.width=Math.round(info.windowWidth*dpi)
  screen.height=Math.round(info.windowHeight*dpi)
  const height=bottom-top
  const ctx=screen.getContext("2d")
  const images=Object.create(null),sounds=Object.create(null)
  const bridge={
    images,
    layer(push,k,angle,x,y) {
      if (!push) return ctx.restore()
      ctx.save()
      ctx.translate(x,y)
      if (angle) ctx.rotate(angle)
      ctx.scale(k,k)
    },
    sprite(key,x,y,k,ox=-.5,oy=-.5) {
      const image=images[key]
      const w=image.width*k,h=image.height*k
      ctx.drawImage(image,x-(ox<0?-ox*w:ox),y-(oy<0?-oy*h:oy),w,h)
    },
    texture(key,bytes,w,h) {
      const surface=wx.createOffscreenCanvas({type:"2d",width:w,height:h})
      const paint=surface.getContext("2d")
      const data=paint.createImageData(w,h)
      data.data.set(bytes)
      paint.putImageData(data,0,0)
      images[key]=surface
    },
    panel() { return true },
    label(text,x,y,w,h,size,color,align) {
      ctx.fillStyle="rgba("+[(color>>16)&255,(color>>8)&255,color&255,(color>>>24)/255].join(",")+")"
      if (size<0) {
        const r=Math.min(-size,w/2,h/2)
        ctx.beginPath()
        ctx.moveTo(x+r,y)
        ctx.arcTo(x+w,y,x+w,y+h,r)
        ctx.arcTo(x+w,y+h,x,y+h,r)
        ctx.arcTo(x,y+h,x,y,r)
        ctx.arcTo(x,y,x+w,y,r)
        ctx.closePath()
        return ctx.fill()
      }
      if (size===0) return ctx.fillRect(x,y,w,h)
      ctx.textBaseline="middle"
      ctx.font=size+"px sans-serif"
      ctx.textAlign=align==="C"?"center":align==="R"?"right":"left"
      ctx.fillText(text,x+(align==="C"?w/2:align==="R"?w:0),y+h/2,w)
    },
    action(type,name) {
      if (type==="edit") {
        wx.showKeyboard({defaultValue:name,maxLength:32,multiple:false,confirmType:"done"})
        return
      }
      if (type==="open") return wx.showModal({title:"项目地址",content:name,showCancel:false})
      if (type!=="sound" || !options.sounds || !options.sounds[name]) return
      if (!sounds[name]) {
        const audio=sounds[name]=wx.createInnerAudioContext()
        audio.src=options.sounds[name]
      }
      sounds[name].stop()
      sounds[name].play()
    }
  }
  if (options.configure) options.configure(bridge,ctx)
  const preload=options.images.map(path=>new Promise((resolve,reject)=>{
    const image=images[path]=wx.createImage()
    image.onload=resolve
    image.onerror=()=>reject(Error("Image load failed: "+path))
    image.src=path
  }))
  let failed
  const failure=new Promise((_,reject)=>{failed=reject})
  const loading=createSoluna({
    canvasGame:bridge,
    print:options.print||console.log,
    instantiateWasm(imports,ready) {
      WXWebAssembly.instantiate("soluna.wasm",imports)
        .then(result=>ready(result.instance,result.module)).catch(failed)
      return {}
    }
  })
  const [runtime]=await Promise.all([Promise.race([loading,failure]),...preload])
  if (options.beforeBoot) options.beforeBoot(runtime.FS)
  if (!runtime._boot(width,height)) throw Error("Lua startup failed")
  let hidden=false,active,stopped=false
  function dispatch(name,x=0,y=0,str="") {
    if (stopped) return
    if (!runtime.ccall("event","number",["string","number","number","string"],[name,x,y,str])) {
      stopped=true
      throw Error("Lua event failed: "+name)
    }
  }
  wx.onKeyboardConfirm(e=>dispatch("nickname",0,0,e.value))
  function touch(name,e) {
    const list=e.changedTouches||e.touches
    if (name==="touch_begin" && active===undefined) active=list[0].identifier
    for (const p of list) {
      if (p.identifier!==active) {
        if (name==="touch_begin") dispatch("secondary",p.clientX*dpi,p.clientY*dpi-top)
        continue
      }
      dispatch(name,p.clientX*dpi,p.clientY*dpi-top)
      if (name==="touch_end") active=undefined
      break
    }
  }
  wx.onTouchStart(e=>touch("touch_begin",e))
  wx.onTouchMove(e=>touch("touch_moved",e))
  wx.onTouchEnd(e=>touch("touch_end",e))
  wx.onTouchCancel(()=>{ active=undefined; dispatch("touch_cancelled") })
  wx.onHide(()=>{
    hidden=true
    active=undefined
    dispatch("blur")
    for (const key of Object.keys(sounds)) sounds[key].stop()
  })
  wx.onShow(()=>{ hidden=false })
  const startTime=Date.now()
  function frame() {
    if (!hidden) {
      ctx.fillStyle=options.background||"#ffffff"
      ctx.fillRect(0,0,width,screen.height)
      ctx.save()
      ctx.translate(0,top)
      ctx.beginPath()
      ctx.rect(0,0,width,height)
      ctx.clip()
      dispatch("frame",Date.now()-startTime)
      ctx.restore()
    }
    requestAnimationFrame(frame)
  }
  frame()
}
