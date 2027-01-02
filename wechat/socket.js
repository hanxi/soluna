// The binary WebSocket subset consumed by soluna-net's netjs bridge.
class Socket {
  constructor(url) {
    this.readyState=0
    this.bufferedAmount=0
    const error=()=>{ this.readyState=3; if (this.onerror) this.onerror() }
    const task=this.task=wx.connectSocket({url,fail:error,complete(){}})
    task.onOpen(()=>{ this.readyState=1; if (this.onopen) this.onopen() })
    task.onMessage(event=>{ if (this.onmessage) this.onmessage(event) })
    task.onError(error)
    task.onClose(()=>{ this.readyState=3; if (this.onclose) this.onclose() })
  }
  send(bytes) {
    const data=typeof bytes==="string" ? bytes :
      bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength)
    const size=data.byteLength||data.length||0
    this.bufferedAmount+=size
    this.task.send({data,fail:()=>{ if (this.onerror) this.onerror() },
      complete:()=>{ this.bufferedAmount-=size }})
  }
  close(code) {
    this.readyState=2
    this.task.close({code})
  }
}
Socket.OPEN=1
module.exports=Socket
