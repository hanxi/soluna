---@meta soluna.font.system

---系统字体模块
---System font module.
---@class soluna.font.system
local font_system = {}

---按字体族名读取系统 TTF/TTC 数据
---Reads system TTF/TTC data by family name.
---@param name string 字体族名 / Font family name
---@param codepoint? integer Android 匹配字形，默认 65 / Android sample code point, default 65
---@param locales? string Android 语言列表，如 "zh-CN" / Android language tags, e.g. "zh-CN"
---@return string? data 字体数据，浏览器请用 font.name("system-ui") / Font data, unavailable on the web
---@return integer? index Android 匹配的集合索引，从零开始 / Android matched face index, zero-based
function font_system.ttfdata(name, codepoint, locales)
end

return font_system
