// Headless adapter around the UNMODIFIED Virtu.dll from BizHawk 1.10.0.
// Initialization, key filtering, frame calls and disk edges mirror that release's
// Computers/AppleII/AppleII.cs. Only observation/capture code is added here.
using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Collections.Generic;
using Jellyfish.Virtu;

class Program {
    static byte[] Field(Memory memory,string name) {
        return (byte[])typeof(Memory).GetField(name,BindingFlags.Instance|BindingFlags.NonPublic).GetValue(memory);
    }
    static void Entry(ZipArchive zip,string name,byte[] data) {
        using(var stream=zip.CreateEntry(name,CompressionLevel.Fastest).Open()) stream.Write(data,0,data.Length);
    }
    static void Main(string[] args) {
        if(args.Length<7)throw new ArgumentException("AppleIIe.rom DiskII.rom disk1 disk2 movie.bk2 output-directory limit [tail]");
        string output=Path.GetFullPath(args[5]);Directory.CreateDirectory(output);
        int limit=int.Parse(args[6]),tail=args.Length>7?int.Parse(args[7]):0;
        var disks=new[]{File.ReadAllBytes(args[2]),File.ReadAllBytes(args[3])};
        using(var machine=new Machine(File.ReadAllBytes(args[0]),File.ReadAllBytes(args[1])))
        using(var movie=ZipFile.OpenRead(args[4]))
        using(var reader=new StreamReader(movie.GetEntry("Input Log.txt").Open()))
        using(var samples=new GZipStream(File.Create(Path.Combine(output,"lowram.bin.gz")),CompressionLevel.Fastest))
        using(var zip=ZipFile.Open(Path.Combine(output,"snapshots.zip"),ZipArchiveMode.Create))
        using(var log=new StreamWriter(Path.Combine(output,"frames.tsv")))
        using(var rngLog=new StreamWriter(Path.Combine(output,"rng.tsv")))
        using(var huntLog=new StreamWriter(Path.Combine(output,"hunt.tsv")))
        using(var raftLog=new StreamWriter(Path.Combine(output,"raft.tsv")))
        using(var raftDetail=new StreamWriter(Path.Combine(output,"raft_detail.tsv")))
        using(var scoreLog=new StreamWriter(Path.Combine(output,"score.tsv")))
        using(var riverLog=new StreamWriter(Path.Combine(output,"river.tsv")))
        using(var survivalLog=new StreamWriter(Path.Combine(output,"survival.tsv")))
        using(var snowLog=new StreamWriter(Path.Combine(output,"snow.tsv")))
        using(var landingLog=new StreamWriter(Path.Combine(output,"raft_landing.tsv")))
        using(var raftResumeLog=new StreamWriter(Path.Combine(output,"raft_resume.tsv"))) {
            machine.BizInitialize();
            int disk=0;
            Action insert=()=>machine.BootDiskII.Drives[0].InsertDisk("junk.dsk",(byte[])disks[disk].Clone(),false);
            insert();
            var zero=Field(machine.Memory,"_ramMainRegion0001");
            var main=Field(machine.Memory,"_ramMainRegion02BF");
            var real=new HashSet<string>(Keyboard.GetKeyNames().Where(k=>k!="White Apple"&&k!="Black Apple"&&k!="Reset"));
            var keys=reader.ReadLine().Split('#')[1].TrimEnd('|').Split('|');
            foreach(string key in keys)if(!real.Contains(key)&&key!="Next Disk"&&key!="Previous Disk")throw new Exception("Unknown movie key: "+key);
            int frame=0;bool previousNext=false,previousPrev=false;string previous="";
            var ram=new byte[0xc000];var pixels=new byte[560*384*4];
            // Optional instruction-boundary observation. This mirrors the
            // original BizFrameAdvance loop without adding emulated cycles.
            bool scoreTrace=args.Length>8&&args[8].Contains("score");int scorePacket=0;bool packetActive=false;var scoreSeen=new HashSet<int>();
            bool riverTrace=args.Length>8&&args[8].Contains("river");int riverNumber=0,riverPhase=0,riverRecordNumber=0;
            bool survivalTrace=args.Length>8&&args[8].Contains("survival"),survivalActive=false,survivalMedical=false;
            int survivalRest=0,survivalDay=0,survivalRecordNumber=0;
            bool snowTrace=args.Length>8&&args[8].Contains("snow"),snowActive=false,snowDelay=false;int snowNumber=0;
            bool daily=args.Length>8&&args[8].Contains("daily");
            bool randomTrace=args.Length>8&&args[8].Contains("rng");
            bool raftTrace=args.Length>8&&args[8].Contains("raft");
            bool raftWork=args.Length>8&&args[8].Contains("raftwork"),raftWorkActive=false;
            bool raftResume=args.Length>8&&args[8].Contains("raftresume"),resumeActive=false,resumeRestored=false,resumeCompacted=false;
            int resumeTick=0,resumeReturn=-1,resumeSeenTick=-1,dialogSeenTick=-1;
            bool raftDialog=args.Length>8&&args[8].Contains("raftdialog");
            bool raftLanding=args.Length>8&&args[8].Contains("raftlanding"),landingActive=false,landingDone=false;int landingReturn=-1;
            bool raftProgress=args.Length>8&&args[8].Contains("raftprogress"),progressActive=false;
            int progressReturn=-1,progressKind=0,progressIndex=0;long progressStart=0;
            var progressBefore=new byte[7680];
            var workCounts=new Dictionary<int,int[]>();
            bool huntTrace=args.Length>8&&args[8].Contains("hunt");
            var high=Field(machine.Memory,"_ramMainRegionE0FF");
            var bank1=Field(machine.Memory,"_ramMainBank1RegionD0DF");
            var bank2=Field(machine.Memory,"_ramMainBank2RegionD0DF");
            bool huntActive=false;int huntReturn=0,huntTicks=0;long observedCycles=0;
            var speakerHigh=typeof(Speaker).GetField("_isHigh",BindingFlags.Instance|BindingFlags.NonPublic);
            var audioType=machine.Speaker.AudioService.GetType();var audioBuffer=audioType.GetField("buff",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);var audioPosition=audioType.GetField("pos",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            var speakerCycles=typeof(Speaker).GetField("_lastCycles",BindingFlags.Instance|BindingFlags.NonPublic);long previousSpeakerCycles=0;int speakerUpdates=0;
            bool speakerPrevious=false;int speakerEdges=0,huntSampleCount=0,huntAudioMin=32767,huntAudioMax=-32768;
            int previousAudioPosition=0;bool previousFrameHunting=false;
            huntLog.WriteLine("kind\tframe\tcycles\ttick\tammo\tscore\ttimer\tstate\tA\tX");
            Action<string> huntRecord=kind=>huntLog.WriteLine(kind+"\t"+frame+"\t"+observedCycles+"\t"+huntTicks+"\t"+
                (high[0xdf1]+256*high[0xdf2])+"\t"+(high[0xdf5]+256*high[0xdf6])+"\t"+
                (high[0xdf3]+256*high[0xdf4])+"\t"+BitConverter.ToString(high,0x15cf,6).Replace("-","")+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX);
            int raftTick=0,raftDispatchLine=-1,glideReturn=-1,glideFrames=0;var raftSeen=new HashSet<int>();
            raftLog.WriteLine("tick\tline\tframe\tcycles\ta\tx\ty\tsp");
            raftDetail.WriteLine("tick\tline\tframe\tcycles\tkind");
            raftResumeLog.WriteLine("tick\tkind\tframe\tcycles\tpc\ta\tx\ty\tsp");
            Action<string> resumeRecord=kind=>{
                Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);
                string tag="raft_resume/"+resumeTick.ToString("D4")+"_"+kind;
                Entry(zip,tag+".bin",ram);
                var lc=new byte[0x4000];Buffer.BlockCopy(bank1,0,lc,0,0x1000);Buffer.BlockCopy(bank2,0,lc,0x1000,0x1000);Buffer.BlockCopy(high,0,lc,0x2000,0x2000);
                Entry(zip,tag+"_lc.bin",lc);
                raftResumeLog.WriteLine(resumeTick+"\t"+kind+"\t"+frame+"\t"+observedCycles+"\t"+machine.Cpu.RPC+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX+"\t"+machine.Cpu.RY+"\t"+machine.Cpu.RS);
            };
            landingLog.WriteLine("tick\tkind\tframe\tcycles\tpc\ta\tx\ty\tsp");
            Action<string> landingRecord=kind=>{
                Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);
                string tag="raft_landing/"+raftTick.ToString("D4")+"_"+kind;Entry(zip,tag+".bin",ram);
                var lc=new byte[0x4000];Buffer.BlockCopy(bank1,0,lc,0,0x1000);Buffer.BlockCopy(bank2,0,lc,0x1000,0x1000);Buffer.BlockCopy(high,0,lc,0x2000,0x2000);Entry(zip,tag+"_lc.bin",lc);
                landingLog.WriteLine(raftTick+"\t"+kind+"\t"+frame+"\t"+observedCycles+"\t"+machine.Cpu.RPC+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX+"\t"+machine.Cpu.RY+"\t"+machine.Cpu.RS);
            };
            scoreLog.WriteLine("tag\tframe\tline\tcycles\tpc\ta\tx\ty\tsp");
            Func<string> programName=()=>{
                int start=zero[0x69]|zero[0x6a]<<8,end=zero[0x6b]|zero[0x6c]<<8;
                if(start!=0x9902||end>0xc000)return "";
                for(int p=start;p+7<=end;p+=7)if(main[p-512]==80&&main[p+1-512]==(78|128)){
                    int count=main[p+2-512],ptr=main[p+3-512]|main[p+4-512]<<8;
                    return ptr>=512&&ptr+count<=0xc000?System.Text.Encoding.ASCII.GetString(main,ptr-512,count):"";
                }
                return "";
            };
            Action<string> scoreRecord=tag=>{
                Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);Entry(zip,"score/"+tag+".bin",ram);
                var lc=new byte[0x4000];Buffer.BlockCopy(bank1,0,lc,0,0x1000);Buffer.BlockCopy(bank2,0,lc,0x1000,0x1000);Buffer.BlockCopy(high,0,lc,0x2000,0x2000);Entry(zip,"score/"+tag+"_lc.bin",lc);
                scoreLog.WriteLine(tag+"\t"+frame+"\t"+(zero[0x75]|zero[0x76]<<8)+"\t"+observedCycles+"\t"+machine.Cpu.RPC+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX+"\t"+machine.Cpu.RY+"\t"+machine.Cpu.RS);
            };
            riverLog.WriteLine("tag\tframe\tline\tcycles\tpc\ta\tx\ty\tsp");
            Action<string> riverRecord=kind=>{
                string tag=riverNumber.ToString("D2")+"_"+(++riverRecordNumber).ToString("D3")+"_"+kind;
                Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);Entry(zip,"river/"+tag+".bin",ram);
                var lc=new byte[0x4000];Buffer.BlockCopy(bank1,0,lc,0,0x1000);Buffer.BlockCopy(bank2,0,lc,0x1000,0x1000);Buffer.BlockCopy(high,0,lc,0x2000,0x2000);Entry(zip,"river/"+tag+"_lc.bin",lc);
                riverLog.WriteLine(tag+"\t"+frame+"\t"+(zero[0x75]|zero[0x76]<<8)+"\t"+observedCycles+"\t"+machine.Cpu.RPC+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX+"\t"+machine.Cpu.RY+"\t"+machine.Cpu.RS);
            };
            survivalLog.WriteLine("tag\tframe\tline\tcycles\tpc\ta\tx\ty\tsp\trest\tday");
            Action<string> survivalRecord=kind=>{
                string tag=(++survivalRecordNumber).ToString("D4")+"_"+kind;
                Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);Entry(zip,"survival/"+tag+".bin",ram);
                survivalLog.WriteLine(tag+"\t"+frame+"\t"+(zero[0x75]|zero[0x76]<<8)+"\t"+observedCycles+"\t"+machine.Cpu.RPC+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX+"\t"+machine.Cpu.RY+"\t"+machine.Cpu.RS+"\t"+survivalRest+"\t"+survivalDay);
            };
            snowLog.WriteLine("tag\tframe\tline\tcycles\tpc\ta\tx\ty\tsp");
            Action<string> snowRecord=kind=>{
                string tag=(++snowNumber).ToString("D4")+"_"+kind;
                Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);Entry(zip,"snow/"+tag+".bin",ram);
                snowLog.WriteLine(tag+"\t"+frame+"\t"+(zero[0x75]|zero[0x76]<<8)+"\t"+observedCycles+"\t"+machine.Cpu.RPC+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX+"\t"+machine.Cpu.RY+"\t"+machine.Cpu.RS);
            };
            bool pendingRandom=false;int randomReturn=0,randomLine=0;string randomSeed="",randomArgument="";
            Func<int,int,string> hex=(address,count)=>BitConverter.ToString(zero,address,count).Replace("-","");
            rngLog.WriteLine("frame\tline\targument\tseed_before\tseed_after");
            int lastLine=-1,day=0;bool activeDay=false;
            var seen=new HashSet<int>();
            Action observe=()=>{
                if(huntTrace && frame>=2000){
                    int pc=machine.Cpu.RPC;
                    if(!huntActive && pc==0xe098 && (zero[0x75]|zero[0x76]<<8)==50011){
                        huntActive=true;int sp=machine.Cpu.RS;
                        huntReturn=(zero[0x100+((sp+1)&255)]|zero[0x100+((sp+2)&255)]<<8)+1;
                        Entry(zip,"hunt/entry_zero.bin",(byte[])zero.Clone());
                    }
                    if(huntActive){
                        bool highNow=(bool)speakerHigh.GetValue(machine.Speaker);
                        if(huntTicks>0 && highNow!=speakerPrevious)speakerEdges++;
                        speakerPrevious=highNow;
                        long speakerNow=(long)speakerCycles.GetValue(machine.Speaker);if(huntTicks>0 && speakerNow!=previousSpeakerCycles)speakerUpdates++;previousSpeakerCycles=speakerNow;
                        if(pc==0xe5ce){Entry(zip,"hunt/seed_zero.bin",(byte[])zero.Clone());huntRecord("seed");}
                        if(pc==0xe0b3){
                            huntTicks++;huntRecord("tick");
                            Entry(zip,"hunt/"+huntTicks.ToString("D4")+"_E0B3.bin",(byte[])high.Clone());
                            var huntHgr=new byte[7680];
                            for(int y=0;y<192;y++)
                                Buffer.BlockCopy(main,0x4000-512+(y&7)*1024+((y>>3)&7)*128+(y>>6)*40,huntHgr,y*40,40);
                            Entry(zip,"hunt/"+huntTicks.ToString("D4")+"_HGR.bin",huntHgr);
                            if(huntTicks==1)Entry(zip,"hunt/initial_zero.bin",(byte[])zero.Clone());
                        }
                        if(pc==0xe6f3)huntRecord("fire");
                        if(pc==0xec29)huntRecord("input");
                        if(pc==0xf50a)huntRecord("range_enter");
                        if(pc==0xf551)huntRecord("range_exit");
                        if(pc==huntReturn){huntRecord("exit");huntActive=false;}
                    }
                }
                int line=zero[0x75]|zero[0x76]<<8;
                if(randomTrace){
                    if(!pendingRandom&&machine.Cpu.RPC==0xefae){
                        pendingRandom=true;randomSeed=hex(0xc9,5);randomLine=line;
                        var argument=new byte[]{zero[0x9d],(byte)((zero[0x9e]&127)|(zero[0xa2]&128)),zero[0x9f],zero[0xa0],zero[0xa1]};
                        randomArgument=BitConverter.ToString(argument).Replace("-","");
                        int sp=machine.Cpu.RS;randomReturn=(zero[0x100+((sp+1)&255)]|zero[0x100+((sp+2)&255)]<<8)+1;
                    }else if(pendingRandom&&machine.Cpu.RPC==randomReturn){
                        rngLog.WriteLine(frame+"\t"+randomLine+"\t"+randomArgument+"\t"+randomSeed+"\t"+hex(0xc9,5));
                        pendingRandom=false;
                    }
                }
                int textPointer=zero[0xb8]|zero[0xb9]<<8;
                if(snowTrace && frame>=13096 && machine.Cpu.RPC==0xd805 && textPointer>=513 && textPointer<0xbffb && main[textPointer-513]==(line&255) && main[textPointer-512]==(line>>8)){
                    if(line==4505)snowRecord("rest");
                    else if(line==4510)snowRecord("rest_end");
                    else if(line==3000){snowActive=true;snowRecord("leg");}
                    else if(snowActive && line==3060)snowRecord("prepared");
                    else if(snowActive && line==3100)snowRecord("day");
                    else if(snowActive && line==3170)snowRecord("scan");
                    else if(snowActive && line==3190)snowRecord("scanned");
                    else if(snowActive && line==3260)snowRecord("after");
                    else if(snowActive && line==550){snowDelay=true;snowRecord("delay");}
                    else if(snowActive && line==570)snowRecord("delay_days");
                    else if(snowActive && snowDelay && line==30000){snowRecord("delay_done");snowDelay=false;}
                    else if(snowActive && line>=10000 && line<=11400 && line%100==0)snowRecord("event");
                    else if(snowActive && line==1000){snowRecord("arrived");snowActive=false;}
                }
                if(survivalTrace && frame>=9275 && machine.Cpu.RPC==0xd805 && textPointer>=513 && textPointer<0xbffb && main[textPointer-513]==(line&255) && main[textPointer-512]==(line>>8)){
                    if(line==4505){survivalActive=true;survivalRest++;survivalRecord("begin");}
                    else if(survivalActive && line==3100){survivalDay++;survivalMedical=false;survivalRecord("day");}
                    else if(survivalActive && line==3260)survivalRecord("after");
                    else if(survivalActive && line==4510){survivalRecord("end");survivalActive=false;}
                    else if(survivalActive && line==10300){survivalMedical=true;survivalRecord("medical");}
                    else if(survivalMedical && line==50005)survivalRecord("death");
                    else if(survivalMedical && line==50010){survivalRecord("terminal");survivalActive=survivalMedical=false;}
                }
                if(riverTrace && riverPhase==5 && machine.Cpu.RPC==0xd805 && line!=3505){riverRecord("returned");riverPhase=0;}
                if(riverTrace && machine.Cpu.RPC==0xd805 && textPointer>=513 && textPointer<0xbffb && main[textPointer-513]==(line&255) && main[textPointer-512]==(line>>8)){
                    if(line==3500){riverNumber++;riverRecordNumber=0;riverPhase=1;riverRecord("entry");}
                    else if(riverPhase==1 && line==50030)riverRecord("choice");
                    else if(riverPhase==1 && (line==50035||line==50080||line==50100||line==50115))riverRecord("method");
                    else if(riverPhase==1 && line==50000){riverRecord("river");riverPhase=2;}
                    else if(riverPhase==2 && line==50030)riverRecord("choice");
                    else if(riverPhase==2 && line==50010)riverRecord("menu");
                    else if(riverPhase==2 && (line==50035||line==50080||line==50100||line==50115))riverRecord("method");
                    else if(riverPhase==2 && line==50000){riverRecord("resolved");riverPhase=3;}
                    else if(riverPhase==3 && line==50020)riverRecord("bank");
                    else if(riverPhase==3 && line==900){riverRecord("animated");riverPhase=4;}
                    else if(riverPhase==4 && line==50000)riverRecord("death");
                    else if(riverPhase==4 && line==3505){riverRecord("finished");riverPhase=5;}
                }
                if(scoreTrace && machine.Cpu.RPC==0xd805 && textPointer>=513 && textPointer<0xbffb && main[textPointer-513]==(line&255) && main[textPointer-512]==(line>>8)){
                    if(line==50050 && main[textPointer+1-512]==0xb9 && main[textPointer+2-512]==(byte)'9'){
                        packetActive=true;scorePacket++;scoreRecord("END_"+scorePacket.ToString("D4")+"_50050");
                    }
                    if(line==50060 && packetActive){scoreRecord("END_"+scorePacket.ToString("D4")+"_50060");packetActive=false;}
                    if((line==130||line==199||line==305||line==310||line==610||line==625||line==630)&&programName()=="WIN"&&scoreSeen.Add(line))scoreRecord("WIN_"+line.ToString("D4"));
                }
                if(raftResume&&raftTick>0){
                    // The first ampersand in30000 is SPACE. Capture its return
                    // after acceptance, excluding the user's waiting time.
                    if(machine.Cpu.RPC==0x3f5&&line==30000&&resumeSeenTick!=raftTick){
                        int sp=machine.Cpu.RS;resumeReturn=(zero[0x100+((sp+1)&255)]|zero[0x100+((sp+2)&255)]<<8)+1;
                        resumeTick=raftTick;resumeSeenTick=raftTick;
                    }
                    // Observation only: first actual SPACE keyboard poll after
                    // the window/footer construction, excluding user wait time.
                    if(raftDialog&&machine.Cpu.RPC==0x67f1&&line==30000&&dialogSeenTick!=raftTick){
                        dialogSeenTick=raftTick;resumeRecord("ready");
                    }
                    if(resumeReturn==machine.Cpu.RPC){
                        resumeReturn=-1;resumeActive=true;resumeRestored=resumeCompacted=false;resumeRecord("accepted");
                    }
                    if(resumeActive&&machine.Cpu.RPC==0xd805){
                        if(line==750&&!resumeRestored){resumeRestored=true;resumeRecord("restored");}
                        if(line==770&&!resumeCompacted){resumeCompacted=true;resumeRecord("compacted");}
                        if(line==1070){resumeRecord("next");resumeActive=false;}
                        if(line==33000){resumeRecord("terminal");resumeActive=false;}
                    }
                }
                bool raftLine=raftTrace&&frame>28693&&machine.Cpu.RPC==0xd805&&textPointer>=513&&textPointer<0xc000&&
                    main[textPointer-513]==(line&255)&&main[textPointer-512]==(line>>8);
                if(raftLanding && !landingDone){
                    if(raftLine && line==900){landingActive=true;landingRecord("entry");}
                    if(landingActive && machine.Cpu.RPC==0x37fa && landingReturn<0){
                        landingRecord("draw_start");int sp=machine.Cpu.RS;landingReturn=(zero[0x100+((sp+1)&255)]|zero[0x100+((sp+2)&255)]<<8)+1;
                    }
                    if(landingActive && machine.Cpu.RPC==landingReturn){landingRecord("draw_end");landingReturn=-2;}
                    if(landingActive && machine.Cpu.RPC==0xd805 && line==33000){landingRecord("disk_gate");landingActive=false;landingDone=true;}
                }
                if(raftLine){
                    if(raftProgress&&line==750&&!raftSeen.Contains(750)){progressActive=true;progressIndex=0;progressReturn=-1;}
                    if(line==1070){raftTick++;raftSeen.Clear();workCounts.Clear();raftWorkActive=raftWork;}
                    if(line==1170 && raftWorkActive){
                        raftWorkActive=false;
                        var detail=new System.Text.StringBuilder("pc\tcycles\tcount\n");
                        foreach(var pair in workCounts.OrderBy(p=>p.Key))for(int c=0;c<pair.Value.Length;c++)if(pair.Value[c]>0)detail.Append(pair.Key.ToString("X4")).Append('\t').Append(c).Append('\t').Append(pair.Value[c]).Append('\n');
                        Entry(zip,"raft_cpu/"+raftTick.ToString("D4")+".tsv",System.Text.Encoding.ASCII.GetBytes(detail.ToString()));
                    }
                    if(raftTick>0&&(line==1070||line==1170||line==700||line==750||line==770||line==950||line==960||line==900)&&raftSeen.Add(line)){
                        Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);
                        Entry(zip,"raft/"+raftTick.ToString("D4")+"_"+line+".bin",ram);
                        raftLog.WriteLine(raftTick+"\t"+line+"\t"+frame+"\t"+observedCycles+"\t"+machine.Cpu.RA+"\t"+machine.Cpu.RX+"\t"+machine.Cpu.RY+"\t"+machine.Cpu.RS);
                        if(line==1070||line==1170){
                            var lc=new byte[0x4000];Buffer.BlockCopy(bank1,0,lc,0,0x1000);Buffer.BlockCopy(bank2,0,lc,0x1000,0x1000);Buffer.BlockCopy(high,0,lc,0x2000,0x2000);
                            Entry(zip,"raft_lc/"+raftTick.ToString("D4")+"_"+line+".bin",lc);
                        }
                    }
                }
                if(raftProgress&&progressActive){
                    if(machine.Cpu.RPC==0x67f1&&line==30000)progressActive=false;
                    if(progressReturn==machine.Cpu.RPC){
                        var hgr=new byte[7680];
                        for(int yy=0;yy<192;yy++)for(int xx=0;xx<40;xx++)hgr[yy*40+xx]=main[0x4000+((yy&7)<<10)+(((yy>>3)&7)<<7)+(yy>>6)*40+xx-512];
                        if(!hgr.SequenceEqual(progressBefore)){
                            string tag="raft_progress/"+raftTick.ToString("D4")+"_"+(++progressIndex).ToString("D2");
                            Entry(zip,tag+".hgr",hgr);
                            raftDetail.WriteLine(raftTick+"\t"+line+"\t"+frame+"\t"+observedCycles+"\tprogress:"+progressKind.ToString("X4")+":"+progressStart+":"+progressIndex);
                        }
                        progressReturn=-1;
                    }
                    int ppc=machine.Cpu.RPC;
                    if(progressReturn<0&&(ppc==0xf457||ppc==0xf53a||ppc==0x76a9||ppc==0x6115)){
                        progressKind=ppc;progressStart=observedCycles;int sp=machine.Cpu.RS;
                        progressReturn=(zero[0x100+((sp+1)&255)]|zero[0x100+((sp+2)&255)]<<8)+1;
                        for(int yy=0;yy<192;yy++)for(int xx=0;xx<40;xx++)progressBefore[yy*40+xx]=main[0x4000+((yy&7)<<10)+(((yy>>3)&7)<<7)+(yy>>6)*40+xx-512];
                    }
                }
                if(raftTrace&&frame>28693&&raftTick>0){
                    if(glideReturn==machine.Cpu.RPC){
                        Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);
                        Entry(zip,"glide/"+(++glideFrames).ToString("D4")+".bin",ram);
                        raftDetail.WriteLine(raftTick+"\t"+line+"\t"+frame+"\t"+observedCycles+"\tampersand_return");glideReturn=-1;
                    }
                    // D805 dispatches an actual BASIC statement. Watching only
                    // CURLIN writes sees transient low/high bytes during GOTO.
                    if(machine.Cpu.RPC==0xd805&&line!=raftDispatchLine){
                        raftDetail.WriteLine(raftTick+"\t"+line+"\t"+frame+"\t"+observedCycles+"\tline");
                        raftDispatchLine=line;
                    }
                    if(line==960&&machine.Cpu.RPC==0x3f5){
                        raftDetail.WriteLine(raftTick+"\t"+line+"\t"+frame+"\t"+observedCycles+"\tampersand");
                        int sp=machine.Cpu.RS;glideReturn=(zero[0x100+((sp+1)&255)]|zero[0x100+((sp+2)&255)]<<8)+1;
                    }
                }
                if(!daily||line==lastLine)return;lastLine=line;
                if(line==3200&&!activeDay){activeDay=true;day++;seen.Clear();}
                if(activeDay&&(line==3200||line==3207||line==3260)&&seen.Add(line)){
                    Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);
                    Entry(zip,"daily/"+day.ToString("D4")+"_"+line+".bin",ram);
                    if(line==3260)activeDay=false;
                }
            };
            Func<int> execute=()=>{
                int pc=machine.Cpu.RPC,cycles=machine.Cpu.Execute();
                if(raftWorkActive){
                    int[] counts;if(!workCounts.TryGetValue(pc,out counts)){counts=new int[16];workCounts.Add(pc,counts);}
                    if(cycles>=counts.Length)throw new Exception("Unexpected instruction cycle count");counts[cycles]++;
                }
                return cycles;
            };
            Action<IEnumerable<string>> advance=buttons=>{
                if(!daily&&!randomTrace&&!raftTrace&&!huntTrace&&!scoreTrace&&!riverTrace){machine.BizFrameAdvance(buttons);return;}
                machine.Lagged=true;machine.DriveLight=false;machine.Keyboard.SetKeys(buttons);
                while(machine.Video.IsVBlank){var cycles=execute();observedCycles+=cycles;machine.Events.HandleEvents(cycles);observe();}
                while(!machine.Video.IsVBlank){var cycles=execute();observedCycles+=cycles;machine.Events.HandleEvents(cycles);observe();}
            };
            log.WriteLine("frame\tdisk\tpc\ttext\tpage2\tvideo_mode\tlagged");
            Action<bool> capture=changed=>{
                Buffer.BlockCopy(zero,0,ram,0,zero.Length);Buffer.BlockCopy(main,0,ram,512,main.Length);
                samples.Write(ram,0,4096);
                if(huntTrace){
                    var buffer=(short[])audioBuffer.GetValue(machine.Speaker.AudioService);int position=(int)audioPosition.GetValue(machine.Speaker.AudioService);
                    if(previousFrameHunting && huntActive){for(int i=previousAudioPosition;i!=position;i=(i+1)%buffer.Length){int value=buffer[i];huntAudioMin=Math.Min(huntAudioMin,value);huntAudioMax=Math.Max(huntAudioMax,value);huntSampleCount++;}}
                    previousAudioPosition=position;previousFrameHunting=huntActive;
                }
                log.WriteLine(frame+"\t"+disk+"\t"+machine.Cpu.RPC+"\t"+machine.Memory.IsText+"\t"+machine.Memory.IsPage2+"\t"+machine.Memory.VideoMode+"\t"+machine.Lagged);
                if(changed||frame%120==0||frame==limit||frame==limit+tail)Entry(zip,"ram/"+frame.ToString("D5")+".bin",ram);
                if(frame%300==0||frame==limit||frame==limit+tail){
                    Buffer.BlockCopy(machine.Video.VideoService.fb,0,pixels,0,pixels.Length);
                    Entry(zip,"video/"+frame.ToString("D5")+".bgra",pixels);
                }
            };
            string line;
            while(frame<limit&&(line=reader.ReadLine())!=null){
                if(!line.StartsWith("|"))continue;
                string state=line.Trim('|');
                if(state.Length<keys.Length||state.Skip(keys.Length).Any(c=>c!='.'))throw new Exception("Unsupported movie fields");
                var active=new HashSet<string>(keys.Where((key,i)=>state[i]!='.'));
                bool next=active.Contains("Next Disk"),prev=active.Contains("Previous Disk");
                if(next&&!previousNext){disk=(disk+1)%disks.Length;insert();}
                else if(prev&&!previousPrev){disk=(disk+disks.Length-1)%disks.Length;insert();}
                previousNext=next;previousPrev=prev;
                advance(active.Where(real.Contains));frame++;
                capture(state!=previous);previous=state;
                if(frame%3000==0){log.Flush();Console.WriteLine("Replayed "+frame+" frames");}
            }
            if(frame!=limit)throw new Exception("Movie ended before requested frame");
            for(int i=0;i<tail;i++){advance(Array.Empty<string>());frame++;capture(false);}
            File.WriteAllText(Path.Combine(output,"hunt_audio.json"),"{\"speaker_updates\":"+speakerUpdates+",\"speaker_edges\":"+speakerEdges+",\"samples\":"+huntSampleCount+",\"min\":"+huntAudioMin+",\"max\":"+huntAudioMax+",\"ticks\":"+huntTicks+"}\n");
            Console.WriteLine("Completed "+frame+" frames; disk "+disk+"; PC "+machine.Cpu.RPC.ToString("X4"));
        }
    }
}
