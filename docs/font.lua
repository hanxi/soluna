---@meta soluna.font

---字体模块
---Font module.
---@class soluna.font
local font = {}

---导入 TrueType 字体数据
---Imports TrueType font data.
---@param data string TTF/TTC 字体数据 / TTF/TTC font data
---@param index? integer 仅加载指定字面（从零开始），跳过字体名注册 / Load one zero-based face directly, without registering names
---@return integer? fontid 指定索引且加载成功时返回 id / Id for a successfully loaded explicit face
function font.import(data, index)
end

---按字体族名获取 font id
---Gets a font id by family name.
---WebAssembly 可用 font.name("system-ui") 直接使用浏览器字体，需要 OffscreenCanvas 2D。
---On WebAssembly, font.name("system-ui") uses browser glyphs when OffscreenCanvas 2D is available.
---@param name string 字体族名 / Font family name
---@return integer? fontid 字体 id；找不到时为 nil / Font id, nil when not found
function font.name(name)
end

---返回字体管理器 C 指针
---Returns the native font manager pointer.
---@return lightuserdata fontcobj 字体管理器指针 / Font manager pointer
function font.cobj()
end

return font
