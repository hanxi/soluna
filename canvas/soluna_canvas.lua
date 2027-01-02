-- Single-threaded subset of the Soluna callback and sprite batch API.
local now,count=0,0
local function load(path)
    local f=io.open(path,"rb")
    if not f then return end
    local data=f:read("a")
    f:close()
    return data
end
local function noop() end
local function preload(list)
    if list.filename then list={list} end
    for _,v in ipairs(list) do canvas.texture(v.filename,v.content,v.w,v.h) end
end
local function sprites(list)
    local result={}
    for _,v in ipairs(list) do
        assert(not v.number or v.number==1,"sliced sprites are not supported")
        result[v.name]=v
    end
    return result
end
package.loaded.soluna={
    platform="wasm",preload=canvas.texture and preload,load_sprites=canvas.texture and sprites,
    set_window_title=noop,load_sounds=noop,
    play_sound=function(name) canvas.action("sound",name) end,
}
package.loaded.ltask={counter=function() return now end}
package.loaded["soluna.file"]={load=load,exist=function(path) return load(path)~=nil end}
package.loaded["soluna.url"]={open=function(url) canvas.action("open",url) end}
package.loaded["soluna.app"]={set_ime_rect=noop}
package.loaded["soluna.material.quad"]={
    quad=function(w,h,color) return {w=w,h=h,color=color} end
}
local batch={}
function batch:layer(...) canvas.layer(...) end
function batch:add(item,x,y)
    if item.filename then
        canvas.sprite(item.filename,x or 0,y or 0,1,item.x or 0,item.y or 0)
    else
        canvas.label("",x or 0,y or 0,item.w,item.h,0,item.color,"")
    end
end

return function(entry,args)
    args.batch=batch
    local game=assert(loadfile(entry))(args) or {}
    callbacks={
        frame=function(ms)
            now=ms/1000
            count=count+1
            if game.frame then game.frame(count) end
        end,
        blur=function() if game.window_focus then game.window_focus(false) end end,
        touch_begin=game.touch_begin,touch_moved=game.touch_moved,
        touch_end=game.touch_end,touch_cancelled=game.touch_cancelled,
        secondary=game.secondary,window_resize=game.window_resize,
        key=game.key,nickname=game.nickname,
    }
    return game
end
