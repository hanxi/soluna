local width,height=...
local start=require "soluna_canvas"
local entry=assert(require("soluna.file").load("entry.txt"))
start(entry,{width=width,height=height})
