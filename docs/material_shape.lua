---@meta soluna.material.shape

---shape material 模块
---Shape material module.
---@class soluna.material.shape
local matshape = {}

---单个顶点的字节数（x, y, nx, ny, coverage）
---Bytes of one vertex (x, y, nx, ny, coverage).
---@type integer
matshape.vertex_size = 0

---创建形状绘制命令
---Creates a shape drawing command.
---@param id integer `soluna.load_shapes` 返回的 id / Shape id returned by `soluna.load_shapes`
---@param color integer ARGB 颜色，alpha 为 0 时补为 0xff / ARGB color; alpha 0 is promoted to 0xff
---@return userdata command 可传给 `batch:add` 的 command / Command for `batch:add`
function matshape.shape(id, color)
end

---读取形状的局部包围盒
---Returns the local bounding box of a shape.
---@param id integer
---@return number minx
---@return number miny
---@return number maxx
---@return number maxy
function matshape.bbox(id)
end

return matshape
