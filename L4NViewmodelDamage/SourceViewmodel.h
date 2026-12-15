#pragma once
// x86, Source L4D2. See Source SDK public/cdll_int.h, icliententitylist.h,
// iclientnetworkable.h, dt_recv.h, materialsystem/imaterial{,var}.h.
// The installed VMaterialSystem080 is not the 079 in the old SDK.
#include <cstdint>
extern "C" int __cdecl strcmp(const char*,const char*);
#include "DamageState.h"
namespace viewmodel {
using U=unsigned;
using Byte=unsigned char;
static_assert(sizeof(void*)==4 && sizeof(damage::ClientClass)==16);

// Only use the public interfaces returned by CreateInterface. Do not retain
// entity, material or material-variable pointers between ticks or maps.
template<unsigned slot,typename R,typename... Args>
R call(void* obj,Args... args) {
    using Fn=R(__thiscall*)(void*,Args...);
    auto f=reinterpret_cast<Fn>((*static_cast<void***>(obj))[slot]);
    return f(obj,args...);
}
struct Interfaces {
    void *engine, *entities, *materials;
    bool active() const {return call<26,bool>(engine) && !call<28,bool>(engine);}
    int local() const {return call<12,int>(engine);}
    damage::ClientClass* playerClass(int id) const {
        auto* n=call<0,void*>(entities,id);
        // In this L4D2 client the networkable has no leading GetIClientUnknown.
        // Slot 1 returns the CTerrorPlayer client class. Slot 2 is NotifyShouldTransmit.
        return n?call<1,damage::ClientClass*>(n):nullptr;
    }
    Byte* player(int id) const {return call<3,Byte*>(entities,id);}
    void* material(const char* path) const {
        return call<71,void*>(materials,path,"Model textures",false,static_cast<const char*>(nullptr));
    }
};
struct Var {
    void* ptr;
    void set(float x) const {call<3,void>(ptr,x);}
    float value() const {return call<27,float>(ptr);}
    char bit() const {
        float x=value();
        return x==0.f?'0':x==1.f?'1':x==-1.f?'-':'?';
    }
};
inline Var variable(void* m,const char* key) {
    bool found=false;
    void* ptr=call<11,void*>(m,key,&found,false);
    return {found?ptr:nullptr};
}
// R6 material contract. Existing VPKs depend on these names.
constexpr const char* paths[]={
#define VIEW(x) "models/survivors/survivor_producer/cc_fp6_gloves_" x
    VIEW("torn_glove_stocking"),VIEW("edge_glove_stocking"),VIEW("backing_body"),
    VIEW("intact_glove_stocking"),VIEW("intact_furry"),VIEW("intact_inner"),VIEW("skin_milltina_body")
#undef VIEW
};
constexpr const char* states[]={"FULL","TORN","BARE"};
struct Sample {int id,hp,down,team;};
enum Result { OK, Menu, NoLocal, NoEntity, NoTable, NoFields, BadValues, NotSurvivor,
              NoMaterial, WrongMaterial, MissingVar, Waiting, Version, Unavailable };
constexpr const char* messages[]={
    "OK","MENU_OR_LOADING","NO_LOCAL_PLAYER","ENTITY_PENDING","RECV_TABLE_MISSING",
    "FIELD_MISSING","FIELD_RANGE_ERROR","NOT_SURVIVOR","MATERIAL_MISSING",
    "WRONG_VPK_OR_ERROR_MATERIAL","VMT_VARIABLE_MISSING","WAIT_MODULES",
    "UNSUPPORTED_BUILD","INTERFACE_MISSING"
};
struct Reader {
    damage::Table* last;
    damage::Fields fields;
    Result read(const Interfaces& api,Sample& s) {
        if(!api.active()) {last=nullptr; return Menu;}
        s.id=api.local();
        if(s.id<1 || s.id>64)return NoLocal;
        auto* cl=api.playerClass(s.id);
        auto* ent=api.player(s.id);
        if(!cl || !ent)return NoEntity;
        auto* t=cl->table;
        if(!t || !t->name || !t->props)return NoTable;
        if(t!=last) {
            if(!fields.find(t))return NoFields;
            last=t;
        }
        // m_iHealth excludes temporary health. Downed HP is a separate
        // pool and must not be interpreted as health above the full threshold.
        s.hp=*reinterpret_cast<const int*>(ent+fields.hp);
        s.down=ent[fields.down];
        s.team=*reinterpret_cast<const int*>(ent+fields.team);
        if(s.team<0 || s.team>4 || s.down>1 || s.hp < -10000 || s.hp>100000)return BadValues;
        return s.team==2?OK:NotSurvivor;
    }
};
struct Masks {
    char goal[8],input[8],seen[8],alpha[8],beforeInput[8],beforeAlpha[8];
};
struct MaterialSet {
    Var visible[7],seen[7],alpha[7];
    Result bind(const Interfaces& api,int& at) {
        for(at=0;at<7;++at) {
            void* m=api.material(paths[at]);
            if(!m)return NoMaterial;
            auto* n=call<0,const char*>(m);
            if(!n || strcmp(paths[at],n))return WrongMaterial;
            visible[at]=variable(m,"$cc_r6_visible");
            seen[at]=variable(m,"$cc_r6_seen");
            alpha[at]=variable(m,"$alpha");
            if(!visible[at].ptr || !seen[at].ptr || !alpha[at].ptr)return MissingVar;
        }
        at=-1;
        return OK;
    }
    // Check all seven first. A partial/mismatched VPK must never hide half a hand.
    void apply(damage::Stage stage,bool reset,Masks& bits) {
        for(int i=0;i<7;++i) {
            const bool on=damage::mask[stage][i];
            bits.goal[i]=on?'1':'0';
            bits.beforeInput[i]=visible[i].bit();
            bits.beforeAlpha[i]=alpha[i].bit();
            if(reset)seen[i].set(-1.f);
            if(reset || bits.beforeInput[i]!=bits.goal[i])visible[i].set(on?1.f:0.f);
            // Also supply the desired alpha directly for the initial bind.
            if(reset || bits.beforeAlpha[i]!=bits.goal[i])alpha[i].set(on?1.f:0.f);
            bits.input[i]=visible[i].bit();
            bits.seen[i]=seen[i].bit();
            bits.alpha[i]=alpha[i].bit();
        }
    }
};
}
