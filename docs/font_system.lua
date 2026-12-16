---@meta soluna.font.system

---系统字体模块
---System font module.
---@class soluna.font.system
local font_system = {}

---按字体族名读取系统 TTF/TTC 数据
---Reads system TTF/TTC data by family name.
---Android matches system family aliases such as "sans-serif" and falls back to the default family.
---@param name string 字体族名 / Font family name
---@param codepoint? integer Android 用于匹配字形的码点 / Codepoint for Android font matching
---@param locales? string Android 字形的语言偏好 / Comma-separated language tags for Android font matching
---@return string? data 字体数据；wasm 或失败时可能为 nil / Font data, nil on wasm or failure
---@return integer? face Android 返回从 0 开始的字体索引 / Zero-based face index on Android
function font_system.ttfdata(name, codepoint, locales)
end

return font_system
