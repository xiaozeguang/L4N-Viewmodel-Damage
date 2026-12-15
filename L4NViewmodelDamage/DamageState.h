#pragma once
#include <cstdint>
namespace damage {
enum Stage { Full, Torn, Bare };
inline Stage stage(int hp,bool down) {
    return down || hp<=50 ? Bare : hp<70 ? Torn : Full;
}
constexpr bool mask[3][7]={
    {0,0,0,1,1,1,0}, {1,1,1,0,1,1,0}, {0,0,0,0,0,0,1}
};
// Minimal Win32 SDK layouts. public/dt_recv.h and client_class.h, l4d2.
struct Table;
struct Prop {
    const char* name; int type, flags, size; bool array;
    void *extra,*item,*lengthProxy,*proxy,*tableProxy;
    Table* child; int offset, stride,count; const char* parent;
};
struct Table { Prop* props; int count; void* decoder; const char* name; };
struct ClientClass { void* create;void* event;const char* name;Table* table; };
static_assert(sizeof(Prop)==60 && sizeof(void*)==4);
inline int field(const Table* t,const char* key,int depth=0) {
    if(!t || !t->props || t->count<1 || t->count>4096 || depth>12)return -1;
    for(int i=0;i<t->count;i++) {
        auto& p=t->props[i];
        if(p.name && !strcmp(p.name,key) && p.type==0 && p.offset>0 && p.offset<65536)return p.offset;
    }
    for(int i=0;i<t->count;i++) {
        auto& p=t->props[i];
        if(p.name && !strcmp(p.name,"baseclass") && p.offset==0)
            return field(p.child,key,depth+1);
    }
    return -1;
}
struct Fields {
    int hp=-1, down=-1, team=-1;
    bool find(Table* table) {
        hp=field(table,"m_iHealth");
        down=field(table,"m_isIncapacitated");
        team=field(table,"m_iTeamNum");
        return hp>0 && down>0 && team>0;
    }
};
}
