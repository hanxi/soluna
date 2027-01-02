// Adapted from soluna-snake (see canvas/LICENSE).
#include <emscripten.h>
#include <lua.h>
#include <lauxlib.h>

static int texture(lua_State *s) {
    const char *key=luaL_checkstring(s,1);
    if (lua_gettop(s)==1) {
        int w=EM_ASM_INT({return Module.canvasGame.images[UTF8ToString($0)].width;},key);
        int h=EM_ASM_INT({return Module.canvasGame.images[UTF8ToString($0)].height;},key);
        luaL_Buffer buf;
        char *dst=luaL_buffinitsize(s,&buf,w*h*4);
        EM_ASM({
            const c=Module.canvasGame.images[UTF8ToString($0)];
            HEAPU8.set(c.getContext('2d').getImageData(0,0,c.width,c.height).data,$1);
        },key,dst);
        luaL_pushresultsize(&buf,w*h*4);
        lua_pushinteger(s,w);
        lua_pushinteger(s,h);
        return 3;
    }
    size_t len;
    const char *rgba=luaL_checklstring(s,2,&len);
    int w=luaL_checkinteger(s,3),h=luaL_checkinteger(s,4);
    luaL_argcheck(s,len==(size_t)w*h*4,2,"invalid pixels");
    EM_ASM({
        Module.canvasGame.texture(UTF8ToString($0), HEAPU8.subarray($1,$1+$2),$3,$4);
    },key,rgba,len,w,h);
    return 0;
}

int soluna_canvas_init(lua_State *L) {
    lua_pushcfunction(L,texture);
    lua_setfield(L,1,"texture");
    return 0;
}
