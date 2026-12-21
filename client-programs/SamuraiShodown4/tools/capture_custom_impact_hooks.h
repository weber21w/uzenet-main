/* Host-only ROM instrumentation. No AVR code or per-contact WRAM dumps. */
static FILE *impact_contacts,*impact_stages,*impact_physics,*impact_scripts;
static unsigned impact_serial;
static bool impact_pending;
struct ImpactPreset {int owner_hp,victim_hp,combo;};
static std::vector<ImpactPreset> impact_presets;
struct PhysicsPending {unsigned pc,field;unsigned char actor[256];};
static PhysicsPending physics_pending[2][3];
static void impact_hex(FILE *f,const unsigned char *p,unsigned n){for(unsigned j=0;j<n;j++)fprintf(f,"%02x",p[j]);}
static void custom_impact_open(const std::string &dir){
    impact_contacts=fopen((dir+"/contacts.csv").c_str(),"w");
    impact_stages=fopen((dir+"/damage-stages.csv").c_str(),"w");
    impact_physics=fopen((dir+"/physics.csv").c_str(),"w");
    impact_scripts=fopen((dir+"/scripts.csv").c_str(),"w");
    if(!impact_contacts||!impact_stages||!impact_physics||!impact_scripts)abort();
    FILE *f=fopen((dir+"/initial.wram").c_str(),"wb");if(!f)abort();fwrite(Memory.RAM,1,131072,f);fclose(f);
    if(const char *p=getenv("SFA2_CUSTOM_PRESETS")){
        f=fopen(p,"r");if(!f)abort();ImpactPreset v;
        while(fscanf(f,"%d %d %d",&v.owner_hp,&v.victim_hp,&v.combo)==3)impact_presets.push_back(v);
        fclose(f);
    }
}
static void custom_impact_field(unsigned local,unsigned period){
    unsigned index=field/period;
    if(local==175&&index<impact_presets.size()){
        auto p=impact_presets[index];
        if(p.owner_hp>=0){Memory.RAM[0x73e]=p.owner_hp;Memory.RAM[0x73f]=p.owner_hp>>8;}
        if(p.victim_hp>=0){Memory.RAM[0x9be]=p.victim_hp;Memory.RAM[0x9bf]=p.victim_hp>>8;}
    }
}
static void custom_impact_instruction(unsigned pc){
    if(pc==0xc0a646){
        if(impact_pending)abort();impact_pending=true;impact_serial++;
        unsigned a=word(0x28),b=word(0x14);
        unsigned index=field/600;
        if(index<impact_presets.size()&&impact_presets[index].combo>=0)Memory.RAM[b+0x4f]=impact_presets[index].combo;
        unsigned char attack[28];unsigned ptr=word(0x1c)|(Memory.RAM[0x1e]<<16);
        for(unsigned j=0;j<28;j++)attack[j]=busbyte(ptr+j);
        fprintf(impact_contacts,"%u,%u,%u,%u,",field,impact_serial,a,b);
        impact_hex(impact_contacts,Memory.RAM+a,256);fprintf(impact_contacts,",");
        impact_hex(impact_contacts,Memory.RAM+b,256);fprintf(impact_contacts,",");
        impact_hex(impact_contacts,attack,28);fprintf(impact_contacts,",");
        unsigned root=Memory.RAM[a+0x3b]?0x980:0x700;
        for(unsigned p:{0x1da5u,0x1d75u,0x1b87u,0x1ab0u,0x1d9eu,0x1aacu})fprintf(impact_contacts,"%02x",Memory.RAM[p]);
        fprintf(impact_contacts,"%02x\n",Memory.RAM[root+0xc7]);
    }
    if(impact_pending){
        bool stage=false;
        for(unsigned p:{0xc0a646u,0xc0a68eu,0xc0a6d4u,0xc0a6e8u,0xc0a6f5u,0xc0a788u,0xc0a7b9u,
                        0xc0a843u,0xc0a855u,0xc0a876u,0xc0a893u,0xc0a8afu,0xc0a917u,0xc0a949u,0xc0a956u,0xc0aa37u})stage|=pc==p;
        if(stage){
            fprintf(impact_stages,"%u,%u,%06x,%u,%u,%u,%u,%u,",field,impact_serial,pc,
                    Registers.A.W,Registers.X.W,Registers.Y.W,Registers.P.B.l,Registers.DB);
            impact_hex(impact_stages,Memory.RAM,48);fprintf(impact_stages,"\n");
        }
        if(pc==0xc0aa37)impact_pending=false;
    }
    unsigned x=Registers.X.W;
    if(x==0x700||x==0x980){
        int kind=pc==0xc1fb54?0:pc==0xc1fbd6?1:pc==0xc1ef44?2:-1;
        if(kind>=0){
            auto &p=physics_pending[x==0x980][kind];if(p.pc)abort();p.pc=pc;p.field=field;
            for(unsigned j=0;j<256;j++)p.actor[j]=Memory.RAM[x+j];
        }
        kind=pc==0xc1fb98?0:pc==0xc1fc0c?1:pc==0xc1ef4a?2:-1;
        if(kind>=0){
            auto &p=physics_pending[x==0x980][kind];
            if(!p.pc||p.field!=field)abort();
            fprintf(impact_physics,"%u,%06x,%u,",field,p.pc,x);
            impact_hex(impact_physics,p.actor,256);fprintf(impact_physics,",");
            impact_hex(impact_physics,Memory.RAM+x,256);fprintf(impact_physics,"\n");p.pc=0;
        }
        if(pc==0xc1ed13){
            fprintf(impact_scripts,"%u,%u,%u,",field,x,word(0));
            impact_hex(impact_scripts,Memory.RAM+x,256);fprintf(impact_scripts,"\n");
        }
    }
}
static void custom_impact_close(){
    if(impact_pending)abort();
    for(auto &a:physics_pending)for(auto &p:a)if(p.pc)abort();
    fclose(impact_contacts);fclose(impact_stages);fclose(impact_physics);fclose(impact_scripts);
}
