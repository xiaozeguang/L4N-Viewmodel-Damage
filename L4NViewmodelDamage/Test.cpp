// x86 ABI test fixture. Nothing is mounted into the game.
#define L4N_VM_FIXTURE
#include "L4NViewmodelDamage.cpp"
extern "C" {
__declspec(dllimport) void __stdcall ExitProcess(unsigned);
__declspec(dllimport) void* __stdcall LoadLibraryW(const wchar_t*);
__declspec(dllimport) int __stdcall PeekMessageW(void*,void*,unsigned,unsigned,unsigned);
__declspec(dllimport) int __stdcall DispatchMessageW(void*);
__declspec(dllimport) void __stdcall Sleep(unsigned);
}
#define CHECK(x) do {if(!(x))ExitProcess(__LINE__);} while(0)
namespace {
struct Mock {
    void** table;
    int id;
    float val;
};
struct Player {int unused,hp,team; Byte down;};
void *eV[29], *lV[4], *nV[3], *sV[72], *mV[12], *vV[28];
Mock e,l,net,ms,materials[7],values[7][3];
damage::ClientClass cl;
int slot=13,absent=-1;
bool ingame=true;
Player human={0,100,2,0},bot={0,10,2,0};
bool __fastcall game(void*,void*){return ingame;}
bool __fastcall loading(void*,void*){return false;}
int __fastcall local(void*,void*){return slot;}
void* __fastcall network(void*,void*,int id){return id==slot?&net:nullptr;}
void* __fastcall entity(void*,void*,int id){return id==13?&human:&bot;}
void* __fastcall clientClass(void*,void*){return &cl;}
void* __fastcall find(void*,void*,const char* path,const char* group,bool complain,const char* prefix){
    CHECK(!strcmp(group,"Model textures")&&!complain&&!prefix);
    for(int i=0;i<7;i++)if(!strcmp(path,paths[i]))return absent==i?nullptr:materials+i;
    return nullptr;
}
const char* __fastcall name(Mock* m,void*){return paths[m->id];}
void* __fastcall lookup(Mock* m,void*,const char* key,bool* found,bool complain){
    CHECK(!complain);
    const char* vars[]={"$cc_r6_visible","$cc_r6_seen","$alpha"};
    for(int i=0;i<3;i++)if(!strcmp(key,vars[i])){*found=true;return &values[m->id][i];}
    *found=false;
    return nullptr;
}
void __fastcall setter(Mock* v,void*,float x){v->val=x;}
float __fastcall getter(Mock* v,void*){return v->val;}
void initMocks() {
    eV[12]=(void*)local;eV[26]=(void*)game;eV[28]=(void*)loading;
    lV[0]=(void*)network;lV[3]=(void*)entity;nV[1]=(void*)clientClass;
    sV[71]=(void*)find;mV[0]=(void*)name;mV[11]=(void*)lookup;
    vV[3]=(void*)setter;vV[27]=(void*)getter;
    e.table=eV;l.table=lV;net.table=nV;ms.table=sV;
    for(int i=0;i<7;i++){
        materials[i]={mV,i,0};
        for(int j=0;j<3;j++)values[i][j]={vV,j,0};
    }
    api={&e,&l,&ms};
}
U when=3000;
void sample(int hp,bool down,const char* bits) {
    human.hp=hp; human.down=down;
    update(when+=250);
    CHECK(lastStatus==OK);
    for(int i=0;i<7;i++) {
        CHECK(values[i][0].val==bits[i]-'0' && values[i][2].val==bits[i]-'0');
        values[i][1].val=values[i][0].val;
    }
    update(when+=250);
    CHECK(lastMask==0);
}
}
extern "C" void __cdecl Tests() {
    initMocks();
    damage::Prop base[2]{},props[2]{};
    damage::Table parent{base,2,nullptr,"DT_Base"},table{props,2,nullptr,"DT_TerrorPlayer"};
    base[0].name="m_iHealth";base[0].offset=4;
    base[1].name="m_iTeamNum";base[1].offset=8;
    props[0].name="baseclass";props[0].child=&parent;
    props[1].name="m_isIncapacitated";props[1].offset=12;
    cl.table=&table;
    note("=== FIXTURE ONLY ===");
    sample(100,false,"0001110");
    sample(70,false,"0001110");
    sample(69,false,"1110110");
    sample(51,false,"1110110");
    sample(50,false,"0000001");
    sample(300,true,"0000001");
    sample(90,true,"0000001");
    sample(1,false,"0000001");
    sample(115,false,"0001110");
    slot=4;
    sample(100,false,"0000001");
    slot=13;
    sample(60,false,"1110110");
    values[2][0].val=0;
    sample(60,false,"1110110");
    human.team=1;update(when+=250);CHECK(lastStatus==NotSurvivor);
    human.team=2;absent=5;human.hp=1;
    update(when+=250);CHECK(lastStatus==NoMaterial && values[0][0].val==1);
    absent=-1;when+=2001;sample(35,false,"0000001");
    ingame=false;update(when+=250);CHECK(lastStatus==Menu);
    ingame=true;props[1].name="unknown";update(when+=250);CHECK(lastStatus==NoFields);
    props[1].name="m_isIncapacitated";sample(60,false,"1110110");
    values[3][1].val=-1;update(when+=1250);CHECK(lastMask==3);
    sample(60,false,"1110110");
    // Load the real DLL, use the L4N interface and dispatch its timer on this thread.
    auto h=LoadLibraryW(L".\\L4NViewmodelDamage.dll");
    CHECK(h);
    auto factory=reinterpret_cast<IL4NPlugin*(*)()>(GetProcAddress(h,"GetL4NPluginInstance"));
    CHECK(factory);
    auto* plugin=factory();
    CHECK(plugin && plugin->GetInterfaceVersion()==2 && !strcmp(plugin->GetName(),"L4NViewmodelDamage"));
    plugin->OnGameLaunch();
    plugin->OnD3DDeviceCreated(nullptr,false);
    unsigned msg[16]{};
    auto startTime=GetTickCount();
    int dispatched=0;
    while(GetTickCount()-startTime<800 && dispatched<3) {
        if(PeekMessageW(msg,nullptr,0x113,0x113,1)) {
            DispatchMessageW(msg);++dispatched;
        } else Sleep(10);
    }
    CHECK(dispatched>=2);
    ExitProcess(0);
}
