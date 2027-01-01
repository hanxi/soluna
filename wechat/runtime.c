// Adapted from soluna-snake web/lite/runtime.c (see LICENSE.canvas).
#include <emscripten.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

static lua_State *L;

EM_JS(void, draw_sprite, (const char *id, double x, double y, double k,double ox,double oy), {
    Module.canvasGame.sprite(UTF8ToString(id), x, y, k, ox, oy);
})
static int sprite(lua_State *s) {
    draw_sprite(luaL_checkstring(s,1),lua_tonumber(s,2),lua_tonumber(s,3),lua_tonumber(s,4),lua_tonumber(s,5),lua_tonumber(s,6));
    return 0;
}

EM_JS(void, draw_layer, (int push, double k, double angle, double x, double y), {
    Module.canvasGame.layer(push,k,angle,x,y);
})
static int layer(lua_State *s) {
    int n=lua_gettop(s);
    if (!n) { draw_layer(0,0,0,0,0); return 0; }
    draw_layer(n,lua_tonumber(s,1),n==4 ? lua_tonumber(s,2) : 0,
               lua_tonumber(s,n-1),lua_tonumber(s,n));
    return 0;
}

EM_JS(void, draw_label, (const char *text, double x, double y, int w, int h, int size, int color, const char *align), {
    Module.canvasGame.label(UTF8ToString(text),x,y,w,h,size,color,UTF8ToString(align));
})
static int label(lua_State *s) {
    draw_label(luaL_checkstring(s,1),lua_tonumber(s,2),lua_tonumber(s,3),
        lua_tointeger(s,4),lua_tointeger(s,5),lua_tointeger(s,6),
        (int)lua_tointeger(s,7),luaL_checkstring(s,8));
    return 0;
}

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

static int action(lua_State *s) {
    EM_ASM({Module.canvasGame.action(UTF8ToString($0),UTF8ToString($1));},
        luaL_checkstring(s,1),luaL_checkstring(s,2));
    return 0;
}

static int check(int status) {
    if (status==LUA_OK) return 1;
    EM_ASM({console.error(UTF8ToString($0));},lua_tostring(L,-1));
    lua_pop(L,1);
    return 0;
}

EMSCRIPTEN_KEEPALIVE int boot(int width,int height) {
    L=luaL_newstate();
    luaL_openlibs(L);
    static const luaL_Reg methods[]={
        {"sprite",sprite},{"layer",layer},{"label",label},
        {"texture",texture},{"action",action},{NULL,NULL}
    };
    luaL_newlib(L,methods);
    lua_setglobal(L,"canvas");
    if (!check(luaL_loadfile(L,"canvas.lua"))) return 0;
    lua_pushinteger(L,width);
    lua_pushinteger(L,height);
    return check(lua_pcall(L,2,0,0));
}

EMSCRIPTEN_KEEPALIVE int event(const char *type,double x,double y,const char *str) {
    lua_getglobal(L,"callbacks");
    lua_getfield(L,-1,type);
    lua_remove(L,-2);
    if (lua_isnil(L,-1)) { lua_pop(L,1); return 1; }
    lua_pushnumber(L,x);
    lua_pushnumber(L,y);
    lua_pushstring(L,str);
    return check(lua_pcall(L,3,0,0));
}
