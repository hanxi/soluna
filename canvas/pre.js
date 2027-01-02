// soluna-net shares its browser bridge with the threaded Soluna build.
var ENVIRONMENT_IS_PTHREAD = false;

// Use the current drawing context so hosts can switch layers between labels.
Module["solunaCanvasLabel"]=function(ctx,font,text,x,y,w,h,size,color,align) {
  ctx.fillStyle="rgba("+[(color>>16)&255,(color>>8)&255,color&255,(color>>>24)/255].join(",")+")"
  if (size<0) {
    const r=Math.min(-size,w/2,h/2)
    ctx.beginPath()
    if (ctx.roundRect) ctx.roundRect(x,y,w,h,r)
    else {
      ctx.moveTo(x+r,y)
      ctx.arcTo(x+w,y,x+w,y+h,r)
      ctx.arcTo(x+w,y+h,x,y+h,r)
      ctx.arcTo(x,y+h,x,y,r)
      ctx.arcTo(x,y,x+w,y,r)
      ctx.closePath()
    }
    ctx.fill()
    return
  }
  if (size===0) return ctx.fillRect(x,y,w,h)
  ctx.textBaseline="middle"
  ctx.font=size+"px "+font
  ctx.textAlign=align==="C"?"center":align==="R"?"right":"left"
  ctx.fillText(text,x+(align==="C"?w/2:align==="R"?w:0),y+h/2,w)
};
