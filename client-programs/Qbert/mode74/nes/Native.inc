/* Generated from the supplied ROM by tools/nes/compile.py. */
goto dispatch;
L814c:; /* ldy imm */
y=(u8)(16);
a=(u8)(0);
L8150:; /* sta aby */
qbert.ram[15+y]=a;
y=({u8 nv=(y-1);z=!nv;nv;});
if(!z)goto L8150;
Return();goto dispatch;
L8290:; /* lda imm */
a=(u8)(0);
qbert.zp[3]=a;
a=({u8 nv=(qbert.zp[31]);z=!nv;nv;});
if(z)goto L8299;
Return();goto dispatch;
L8299:; /* lda imm */
a=(u8)(208);
y=({u8 nv=(qbert.zp[72]);z=!nv;nv;});
if(z)goto L82a1;
a=(u8)(211);
L82a1:; /* sta zp */
qbert.zp[4]=a;
a=(u8)(qbert.zp[72]);
value=a;value=(u8)(value<<1);a=value;
c=0;
value=qbert.zp[72];tmp=(u16)a+value+c;a=(u8)(tmp);
y=(u8)(a);
a=(u8)(NesRead((u16)(2001+y)));
Push(a);
y=(u8)(7);
qbert.zp[5]=y;
x=(u8)(1);
y=(u8)(0);
a=(u8)(3);
qbert.zp[0]=a;
c=0;
L82bb:; /* lda izy */
a=(u8)(NesRead(((qbert.zp[4]|((u16)qbert.zp[5]<<8))+y)));
Push(130);Push(191);goto L8303;
L82c0:; /* sta izy */
NesWrite(((qbert.zp[4]|((u16)qbert.zp[5]<<8))+y),a);
y=(u8)(y+1);
x=(u8)(x+1);
value=({u8 nv=(qbert.zp[0]-1);z=!nv;nv;});qbert.zp[0]=value;
if(!z)goto L82bb;
a=NZ(Pull());
x=(u8)(qbert.zp[72]);
value=qbert.zp[(u8)(74+x)];c=a>=value;
if(!c)goto L82d7;
y=(u8)(1);
value=NesRead(((qbert.zp[4]|((u16)qbert.zp[5]<<8))+y));c=a>=value;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto L82fc;
if(!c)goto L82fc;
L82d7:; /* ldy imm */
y=(u8)(1);
a=(u8)(NesRead(((qbert.zp[4]|((u16)qbert.zp[5]<<8))+y)));
x=(u8)(qbert.zp[72]);
value=qbert.zp[(u8)(74+x)];c=a>=value;
if(!c)goto L82fc;
x=(u8)(18);
y=(u8)(qbert.zp[72]);
a=(u8)(NesRead((u16)(74+y)));
c=0;
Push(130);Push(235);goto L82ff;
L82ec:; /* bcc rel */
if(!c)goto L82ee;
L82ee:; /* ldx zp */
x=(u8)(qbert.zp[72]);
qbert.zp[(u8)(74+x)]=a;
value=(u8)(qbert.zp[76]+1);qbert.zp[76]=value;
Push(130);Push(246);goto L8236;
L82f7:; /* lda imm */
a=(u8)(48);
Push(130);Push(251);goto Lcbc3;
L82fc:; /* jmp abs */
goto L832d;
L82ff:; /* stx zp */
qbert.zp[0]=x;
x=(u8)(0);
L8303:; /* sta zp */
qbert.zp[7]=a;
a=(u8)(a&240);
qbert.zp[6]=a;
a=(u8)(a^qbert.zp[7]);
qbert.zp[7]=a;
a=(u8)(qbert.zp[(u8)(0+x)]);
a=(u8)(a&15);
value=qbert.zp[7];tmp=(u16)a+value+c;a=(u8)(tmp);
value=10;c=a>=value;
if(!c)goto L8319;
value=5;tmp=(u16)a+value+c;c=tmp>255;a=(u8)(tmp);
L8319:; /* adc zp */
value=qbert.zp[6];tmp=(u16)a+value+c;c=tmp>255;a=(u8)(tmp);
qbert.zp[6]=a;
a=(u8)(qbert.zp[(u8)(0+x)]);
a=(u8)(a&240);
value=qbert.zp[6];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto L8329;
value=160;c=a>=value;
if(!c)goto L832c;
L8329:; /* sbc imm */
value=160^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
c=1;
L832c:; /* rts imp */
Return();goto dispatch;
L9c73:; /* lda zp */
a=(u8)(qbert.zp[52]);
value=5;c=a>=value;
if(!c)goto L9c85;
value=7;c=a>=value;
if(c)goto L9c85;
Push(156);Push(127);goto La1a4;
L9c80:; /* lda zp */
a=({u8 nv=(qbert.zp[53]);z=!nv;nv;});
if(z)goto L9c85;
Return();goto dispatch;
L9c85:; /* lda zp */
a=(u8)(qbert.zp[52]);
Push(156);Push(137);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(40073+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-40074)/2)){case 6:goto L9ef1;case 7:goto L9f3d;case 8:goto L9f5f;case 9:goto La047;case 10:goto La077;default:pc=40071;goto fault;}
L9e6c:; /* clc imp */
c=0;
a=(u8)(x);
value=16;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
goto L84a1;
L9ee2:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(qbert.zp[(u8)(97+x)]);
Push(158);Push(232);goto Lc4e3;
L9ee9:; /* lda imm */
a=(u8)(7);
qbert.zp[52]=a;
Return();goto dispatch;
L9ef1:; /* jsr abs */
Push(158);Push(243);goto Le4c6;
L9ef4:; /* jsr abs */
Push(158);Push(246);goto Lc12e;
L9ef7:; /* beq rel */
if(z)goto L9ee2;
a=(u8)(qbert.zp[83]);
value=8;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto L9f2b;
a=(u8)(qbert.zp[84]);
value=8;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto L9f2b;
Push(159);Push(7);goto Lb9c3;
L9f08:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(qbert.zp[(u8)(83+x)]);
value=11;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto L9f34;
value=12;c=a>=value;
if(c)goto L9f25;
a=({u8 nv=(qbert.zp[134]);z=!nv;nv;});
if(z)goto L9f25;
value=1;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto L9f2b;
a=(u8)(7);
qbert.zp[(u8)(83+x)]=a;
value=(u8)(qbert.zp[134]+1);qbert.zp[134]=value;
goto L9f2b;
L9f25:; /* jsr abs */
qbert.zp[0x52]=NesTarget();
Push(159);Push(39);goto La7c5;
L9f28:; /* jsr abs */
Push(159);Push(42);goto Lb123;
L9f2b:; /* jsr abs */
qbert.zp[0x52]=qbert.primary;
Push(159);Push(45);goto Lc7c8;
L9f2e:; /* jsr abs */
Push(159);Push(48);goto Lc1f1;
L9f31:; /* jmp abs */
goto L832d;
L9f34:; /* lda imm */
a=(u8)(0);
qbert.zp[136]=a;
a=(u8)(11);
qbert.zp[52]=a;
Return();goto dispatch;
L9f3d:; /* jsr abs */
Push(159);Push(63);goto L832d;
L9f40:; /* lda imm */
a=(u8)(168);
qbert.zp[35]=a;
y=(u8)(2);
a=(u8)(0);
qbert.ram[554]=a;
L9f4b:; /* sta aby */
qbert.ram[16+y]=a;
y=(u8)(y+1);
value=9;({u8 nv=(y-value);z=!nv;nv;});
if(!z)goto L9f4b;
value=(u8)(qbert.zp[52]+1);qbert.zp[52]=value;
a=(u8)(0);
Push(159);Push(89);goto Lcbc3;
L9f5a:; /* lda imm */
a=(u8)(31);
goto Lcbc3;
L9f5f:; /* dec zp */
value=({u8 nv=(qbert.zp[35]-1);z=!nv;nv;});qbert.zp[35]=value;
if(z)goto L9f9e;
a=(u8)(qbert.zp[27]);
a=({u8 nv=(a&7);z=!nv;nv;});
if(!z)goto L9fda;
value=(u8)(qbert.zp[138]+1);qbert.zp[138]=value;
x=(u8)(qbert.zp[73]);
Push(159);Push(111);goto L9e6c;
L9f70:; /* ldy zp */
y=(u8)(qbert.zp[30]);
a=(u8)(NesRead((u16)(752+y)));
qbert.zp[0]=a;
a=(u8)(NesRead((u16)(756+y)));
qbert.zp[1]=a;
a=(u8)(qbert.zp[138]);
a=(u8)(a&3);
x=(u8)(a);
L9f81:; /* dex imp */
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto L9f93;
a=(u8)(qbert.zp[0]);
qbert.zp[2]=a;
a=(u8)(qbert.zp[1]);
qbert.zp[0]=a;
a=(u8)(qbert.zp[2]);
qbert.zp[1]=a;
goto L9f81;
L9f93:; /* lda zp */
a=(u8)(qbert.zp[0]);
NesWrite((u16)(752+y),a);
a=(u8)(qbert.zp[1]);
NesWrite((u16)(756+y),a);
Return();goto dispatch;
L9f9e:; /* lda zp */
a=(u8)(qbert.zp[73]);
c=0;
value=16;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Push(159);Push(165);goto L84a1;
L9fa6:; /* ldy imm */
y=(u8)(9);
qbert.ram[80]=y;
a=(u8)(0);
qbert.ram[81]=a;
a=(u8)(64);
qbert.zp[35]=a;
value=(u8)(qbert.zp[52]+1);qbert.zp[52]=value;
Return();goto dispatch;
L9fb7:; /* lda imm */
a=(u8)(70);
Push(159);Push(187);goto L84a1;
L9fbc:; /* ldy zp */
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(40995+y)));
y=(u8)(qbert.zp[30]);
NesWrite((u16)(765+y),a);
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(40959+y)));
y=(u8)(qbert.zp[30]);
NesWrite((u16)(764+y),a);
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(40923+y)));
y=(u8)(qbert.zp[30]);
NesWrite((u16)(763+y),a);
L9fda:; /* rts imp */
Return();goto dispatch;
La047:; /* lda zp */
a=({u8 nv=(qbert.zp[35]);z=!nv;nv;});
if(z)goto La04e;
value=(u8)(qbert.zp[35]-1);qbert.zp[35]=value;
Return();goto dispatch;
La04e:; /* ldy abs */
y=(u8)(qbert.ram[80]);
a=({u8 nv=(qbert.ram[80+y]);z=!nv;nv;});
if(z)goto La05f;
a=(u8)(qbert.zp[27]);
a=({u8 nv=(a&15);z=!nv;nv;});
if(!z)goto La076;
Push(160);Push(94);goto La0e1;
La05f:; /* inc abs */
value=(u8)(qbert.ram[80]+1);qbert.ram[80]=value;
y=(u8)(qbert.ram[80]);
value=16;({u8 nv=(y-value);z=!nv;nv;});
if(z)goto La06b;
if(!z)goto La076;
La06b:; /* lda imm */
a=(u8)(128);
qbert.zp[35]=a;
a=(u8)(0);
qbert.ram[320]=a;
value=(u8)(qbert.zp[52]+1);qbert.zp[52]=value;
La076:; /* rts imp */
Return();goto dispatch;
La077:; /* lda zp */
a=(u8)(qbert.zp[27]);
a=({u8 nv=(a&1);z=!nv;nv;});
if(!z)goto La0b2;
value=({u8 nv=(qbert.zp[35]-1);z=!nv;nv;});qbert.zp[35]=value;
if(z)goto La0b3;
a=(u8)(qbert.zp[35]);
value=96;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto La0b2;
a=(u8)(qbert.ram[320]);
x=(u8)(qbert.zp[73]);
value=NesRead((u16)(41292+x));c=a>=value;
if(c)goto La0b2;
a=(u8)(qbert.zp[27]);
value=a;value=(u8)(value>>1);a=value;
value=a;c=value&1;value=(u8)(value>>1);a=value;
if(!c)goto La09c;
a=(u8)(47);
Push(160);Push(155);goto Lcbc3;
La09c:; /* lda imm */
a=(u8)(5);
qbert.zp[1]=a;
a=(u8)(0);
qbert.zp[2]=a;
Push(160);Push(166);goto L8290;
La0a7:; /* jsr abs */
Push(160);Push(169);goto L832d;
La0aa:; /* jsr abs */
Push(160);Push(172);goto L9fb7;
La0ad:; /* inc abs */
value=(u8)(qbert.ram[320]+1);qbert.ram[320]=value;
value=(u8)(qbert.zp[35]+1);qbert.zp[35]=value;
La0b2:; /* rts imp */
Return();goto dispatch;
La0b3:; /* lda imm */
a=(u8)(0);
qbert.ram[555]=a;
value=(u8)(qbert.zp[73]+1);qbert.zp[73]=value;
a=(u8)(qbert.zp[73]);
value=36;c=a>=value;
if(!c)goto La0cf;
x=(u8)(qbert.zp[82]);
a=(u8)(8);
qbert.zp[(u8)(78+x)]=a;
a=(u8)(0);
qbert.zp[144]=a;
a=(u8)(12);
qbert.zp[52]=a;
Return();goto dispatch;
La0cf:; /* and imm */
a=({u8 nv=(a&3);z=!nv;nv;});
if(!z)goto La0dd;
a=(u8)(1);
La0d5:; /* sta zp */
qbert.zp[52]=a;
Push(160);Push(217);goto L814c;
La0da:; /* jmp abs */
goto L83e0;
La0dd:; /* lda imm */
a=({u8 nv=(3);z=!nv;nv;});
if(!z)goto La0d5;
La0e1:; /* lda imm */
a=(u8)(0);
qbert.ram[16+y]=a;
a=(u8)(5);
qbert.zp[1]=a;
a=(u8)(0);
qbert.zp[2]=a;
Push(160);Push(240);goto L8290;
La0f1:; /* ldx abs */
x=(u8)(qbert.ram[81]);
value=(u8)(qbert.ram[81]+1);qbert.ram[81]=value;
a=(u8)(NesRead((u16)(41213+x)));
goto Lcbc3;
La1a4:; /* lda zp */
a=(u8)(qbert.zp[31]);
a=(u8)(a|qbert.zp[54]);
a=({u8 nv=(a|qbert.zp[29]);z=!nv;nv;});
if(!z)goto La1c8;
a=(u8)(qbert.zp[245]);
y=({u8 nv=(qbert.zp[53]);z=!nv;nv;});
if(!z)goto La1c0;
a=({u8 nv=(a&16);z=!nv;nv;});
if(z)goto La1c8;
a=(u8)(1);
qbert.zp[53]=a;
a=(u8)(69);
goto Lcbc3;
La1c0:; /* and imm */
a=({u8 nv=(a&16);z=!nv;nv;});
if(z)goto La1c8;
a=(u8)(0);
qbert.zp[53]=a;
La1c8:; /* rts imp */
Return();goto dispatch;
La7c5:; /* ldx imm */
x=(u8)(2);
qbert.ram[513]=x;
y=(u8)(qbert.zp[82]);
a=(u8)(NesRead((u16)(83+y)));
value=12;c=a>=value;
if(!c)goto La7d6;
goto La866;
La7d6:; /* lda abs */
a=({u8 nv=(qbert.ram[554]);z=!nv;nv;});
if(!z)goto La850;
Push(167);Push(221);goto La880;
La7de:; /* inc abs */
value=(u8)(qbert.ram[548]+1);qbert.ram[548]=value;
a=(u8)(qbert.ram[548]);
value=qbert.zp[17];c=a>=value;
if(!c)goto La83e;
a=(u8)(0);
qbert.ram[548]=a;
a=(u8)(1);
qbert.ram[549]=a;
La7f2:; /* lda abx */
a=({u8 nv=(qbert.ram[0+x]);z=!nv;nv;});
if(!z)goto La83e;
a=({u8 nv=(qbert.ram[549]);z=!nv;nv;});
if(z)goto La83e;
Push(167);Push(254);goto La871;
La7ff:; /* lda abs */
a=(u8)(qbert.ram[546]);
y=(u8)(a);
a=({u8 nv=(NesRead(((qbert.zp[22]|((u16)qbert.zp[23]<<8))+y)));z=!nv;nv;});
qbert.ram[529+x]=a;
if(!z)goto La81a;
y=({u8 nv=(qbert.ram[550]);z=!nv;nv;});
if(z)goto La81a;
value=(u8)(qbert.ram[546]+1);qbert.ram[546]=value;
y=(u8)(qbert.ram[546]);
a=(u8)(NesRead(((qbert.zp[22]|((u16)qbert.zp[23]<<8))+y)));
qbert.ram[529+x]=a;
La81a:; /* lda imm */
a=(u8)(1);
qbert.zp[(u8)(107+x)]=a;
Push(168);Push(32);goto La8c1;
La821:; /* jsr abs */
Push(168);Push(35);goto La913;
La824:; /* lda imm */
a=(u8)(0);
qbert.ram[549]=a;
y=(u8)(qbert.zp[73]);
value=(u8)(qbert.ram[546]+1);qbert.ram[546]=value;
a=(u8)(qbert.ram[546]);
value=NesRead((u16)(44328+y));({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto La83e;
a=(u8)(0);
qbert.ram[546]=a;
value=(u8)(qbert.ram[555]+1);qbert.ram[555]=value;
La83e:; /* lda abx */
a=(u8)(qbert.ram[0+x]);
a=({u8 nv=(a&30);z=!nv;nv;});
if(z)goto La848;
Push(168);Push(71);goto La9b6;
La848:; /* inx imp */
x=(u8)(x+1);
qbert.ram[513]=x;
value=9;c=x>=value;
if(!c)goto La7f2;
La850:; /* inc abs */
value=(u8)(qbert.ram[83]+1);qbert.ram[83]=value;
a=(u8)(qbert.ram[83]);
value=12;c=a>=value;
if(c)goto La85f;
a=(u8)(0);
qbert.ram[83]=a;
La85f:; /* rts imp */
Return();goto dispatch;
La866:; /* lda imm */
a=(u8)(0);
qbert.ram[548]=a;
qbert.ram[549]=a;
goto La83e;
La871:; /* lda zp */
a=(u8)(qbert.zp[73]);
value=a;value=(u8)(value<<1);a=value;
y=(u8)(a);
a=(u8)(NesRead((u16)(44248+y)));
qbert.zp[22]=a;
a=(u8)(NesRead((u16)(44249+y)));
qbert.zp[23]=a;
Return();goto dispatch;
La880:; /* ldy abs */
y=(u8)(qbert.ram[555]);
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
a=(u8)(a&47);
c=1;
value=NesRead((u16)(43936+y))^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[13]=a;
y=(u8)(qbert.zp[82]);
a=(u8)(NesRead((u16)(2008+y)));
value=10;c=a>=value;
if(!c)goto La89b;
a=(u8)(8);
La89b:; /* tay imp */
y=(u8)(a);
a=(u8)(qbert.zp[13]);
c=1;
value=NesRead((u16)(43766+y))^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[16]=a;
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(44040+y)));
c=1;
value=16^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[17]=a;
value=48;c=a>=value;
if(!c)goto La8b7;
value=160;c=a>=value;
if(c)goto La8bc;
Return();goto dispatch;
La8b7:; /* lda imm */
a=(u8)(53);
qbert.zp[17]=a;
Return();goto dispatch;
La8bc:; /* lda imm */
a=(u8)(128);
qbert.zp[17]=a;
Return();goto dispatch;
La8c1:; /* lda abx */
a=(u8)(qbert.ram[529+x]);
value=3;c=a>=value;
if(!c)goto La8cf;
value=7;c=a>=value;
if(c)goto La8cf;
goto La8e4;
La8cf:; /* ldy zpx */
y=(u8)(qbert.zp[(u8)(107+x)]);
y=(u8)(y-1);
qbert.zp[6]=y;
a=(u8)(qbert.ram[529+x]);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
c=0;
value=qbert.zp[6];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
y=(u8)(a);
a=(u8)(NesRead((u16)(44212+y)));
qbert.ram[16+x]=a;
Return();goto dispatch;
La8e4:; /* lda abx */
a=(u8)(qbert.ram[529+x]);
c=1;
value=3^255;tmp=(u16)a+value+c;a=(u8)(tmp);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
qbert.zp[13]=a;
a=(u8)(qbert.zp[(u8)(107+x)]);
value=4;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto La909;
value=1;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto La909;
La8fb:; /* lda zp */
a=(u8)(qbert.zp[13]);
c=0;
value=qbert.ram[83];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
y=(u8)(a);
a=(u8)(NesRead((u16)(43794+y)));
qbert.ram[16+x]=a;
Return();goto dispatch;
La909:; /* lda zp */
a=(u8)(qbert.zp[13]);
c=0;
value=16;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[13]=a;
goto La8fb;
La913:; /* lda imm */
a=(u8)(2);
qbert.ram[0+x]=a;
a=(u8)(qbert.ram[529+x]);
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto La92d;
value=6;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto La935;
y=(u8)(qbert.zp[73]);
a=({u8 nv=(NesRead((u16)(43968+y)));z=!nv;nv;});
if(z)goto La93d;
goto La97b;
La92d:; /* lda imm */
a=(u8)(16);
qbert.ram[128+x]=a;
goto La970;
La935:; /* lda imm */
a=(u8)(240);
qbert.ram[128+x]=a;
goto La970;
La93d:; /* lda imm */
a=(u8)(16);
qbert.ram[96+x]=a;
Push(169);Push(68);goto La99c;
La945:; /* lda abs */
a=({u8 nv=(qbert.ram[547]);z=!nv;nv;});
if(!z)goto La954;
a=(u8)(qbert.zp[60]);
a=(u8)(a&3);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
qbert.ram[547]=a;
La954:; /* ldy abs */
y=(u8)(qbert.ram[547]);
a=(u8)(NesRead((u16)(44008+y)));
y=(u8)(a);
a=(u8)(NesRead(((qbert.zp[8]|((u16)qbert.zp[9]<<8))+y)));
qbert.ram[128+x]=a;
value=(u8)(qbert.ram[547]+1);qbert.ram[547]=value;
a=(u8)(qbert.ram[547]);
value=32;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto La96f;
a=(u8)(0);
qbert.ram[547]=a;
La96f:; /* rts imp */
Return();goto dispatch;
La970:; /* jsr abs */
Push(169);Push(114);goto La9a9;
La973:; /* ldy imm */
y=(u8)(0);
a=(u8)(NesRead(((qbert.zp[8]|((u16)qbert.zp[9]<<8))+y)));
qbert.ram[96+x]=a;
Return();goto dispatch;
La97b:; /* lda imm */
a=(u8)(16);
qbert.ram[96+x]=a;
Push(169);Push(130);goto La99c;
La983:; /* lda zp */
a=(u8)(qbert.zp[60]);
a=(u8)(a&1);
y=(u8)(a);
a=(u8)(NesRead(((qbert.zp[8]|((u16)qbert.zp[9]<<8))+y)));
qbert.ram[128+x]=a;
Return();goto dispatch;
La99c:; /* ldy imm */
y=(u8)(0);
a=(u8)(NesRead((u16)(43922+y)));
qbert.zp[8]=a;
a=(u8)(NesRead((u16)(43923+y)));
qbert.zp[9]=a;
Return();goto dispatch;
La9a9:; /* ldy imm */
y=(u8)(2);
a=(u8)(NesRead((u16)(43922+y)));
qbert.zp[8]=a;
a=(u8)(NesRead((u16)(43923+y)));
qbert.zp[9]=a;
Return();goto dispatch;
La9b6:; /* lda abx */
a=(u8)(qbert.ram[0+x]);
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;c=value&1;value=(u8)(value>>1);a=value;
if(c)goto La9da;
value=a;c=value&1;value=(u8)(value>>1);a=value;
if(c)goto Laa09;
value=a;c=value&1;value=(u8)(value>>1);a=value;
if(c)goto Laa37;
Push(169);Push(198);goto Laa50;
La9c7:; /* lda abx */
a=(u8)(qbert.ram[128+x]);
value=16;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto La9f4;
value=240;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Laa22;
a=(u8)(4);
qbert.ram[0+x]=a;
Push(169);Push(217);goto Laa6a;
La9da:; /* inc abx */
value=(u8)(qbert.ram[96+x]+1);qbert.ram[96+x]=value;
value=(u8)(qbert.ram[96+x]+1);qbert.ram[96+x]=value;
a=(u8)(qbert.ram[32+x]);
c=1;
value=qbert.ram[96+x]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=({u8 nv=(tmp);z=!nv;nv;});
if(!z)goto La9f3;
a=(u8)(1);
qbert.ram[0+x]=a;
a=(u8)(qbert.zp[(u8)(97+x)]);
Push(169);Push(242);goto Lc4e3;
La9f3:; /* rts imp */
Return();goto dispatch;
La9f4:; /* jsr abs */
Push(169);Push(246);goto Laab8;
La9f7:; /* lda aby */
a=(u8)(NesRead((u16)(44180+y)));
qbert.zp[(u8)(97+x)]=a;
Push(169);Push(254);goto Laac1;
La9ff:; /* inc abx */
value=(u8)(qbert.ram[160+x]+1);qbert.ram[160+x]=value;
a=(u8)(qbert.ram[160+x]);
value=10;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Laa1c;
Laa09:; /* jsr abs */
Push(170);Push(11);goto Laae5;
Laa0c:; /* inc abx */
value=(u8)(qbert.ram[128+x]+1);qbert.ram[128+x]=value;
a=(u8)(qbert.zp[7]);
value=qbert.ram[32+x];({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Laa1c;
a=(u8)(1);
qbert.ram[0+x]=a;
Return();goto dispatch;
Laa1c:; /* lda imm */
a=(u8)(8);
qbert.ram[0+x]=a;
Return();goto dispatch;
Laa22:; /* jsr abs */
Push(170);Push(36);goto Laab8;
Laa25:; /* lda aby */
a=(u8)(NesRead((u16)(44196+y)));
qbert.zp[(u8)(97+x)]=a;
Push(170);Push(44);goto Laac1;
Laa2d:; /* inc abx */
value=(u8)(qbert.ram[160+x]+1);qbert.ram[160+x]=value;
a=(u8)(qbert.ram[160+x]);
value=10;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Laa4a;
Laa37:; /* jsr abs */
Push(170);Push(57);goto Laae5;
Laa3a:; /* dec abx */
value=(u8)(qbert.ram[128+x]-1);qbert.ram[128+x]=value;
a=(u8)(qbert.zp[7]);
value=qbert.ram[32+x];({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Laa4a;
a=(u8)(1);
qbert.ram[0+x]=a;
Return();goto dispatch;
Laa4a:; /* lda imm */
a=(u8)(16);
qbert.ram[0+x]=a;
Return();goto dispatch;
Laa50:; /* ldy imm */
y=(u8)(0);
a=(u8)(NesRead((u16)(44080+y)));
qbert.zp[14]=a;
a=(u8)(NesRead((u16)(44081+y)));
qbert.zp[15]=a;
Return();goto dispatch;
Laa6a:; /* lda abx */
a=(u8)(qbert.ram[128+x]);
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;c=value&1;value=(u8)(value>>1);a=value;
qbert.zp[0]=a;
if(c)goto Laa93;
y=(u8)(qbert.zp[0]);
Laa78:; /* sty zpx */
qbert.zp[(u8)(97+x)]=y;
a=({u8 nv=(NesRead(((qbert.zp[14]|((u16)qbert.zp[15]<<8))+y)));z=!nv;nv;});
qbert.ram[32+x]=a;
if(!z)goto Laab2;
a=(u8)(y);
c=0;
value=16;tmp=(u16)a+value+c;a=(u8)(tmp);
y=(u8)(a);
value=(u8)(qbert.ram[551]+1);qbert.ram[551]=value;
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Laa78;
a=(u8)(128);
qbert.ram[0+x]=a;
Return();goto dispatch;
Laa93:; /* clc imp */
c=0;
value=8;tmp=(u16)a+value+c;a=(u8)(tmp);
y=(u8)(a);
qbert.zp[(u8)(97+x)]=y;
a=({u8 nv=(NesRead(((qbert.zp[14]|((u16)qbert.zp[15]<<8))+y)));z=!nv;nv;});
qbert.ram[32+x]=a;
if(!z)goto Laab2;
a=(u8)(y);
c=0;
value=16;tmp=(u16)a+value+c;a=(u8)(tmp);
y=(u8)(a);
value=(u8)(qbert.ram[552]+1);qbert.ram[552]=value;
value=4;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Laa78;
a=(u8)(128);
qbert.ram[0+x]=a;
Return();goto dispatch;
Laab2:; /* lda imm */
a=(u8)(4);
qbert.ram[0+x]=a;
Return();goto dispatch;
Laab8:; /* lda abx */
a=(u8)(qbert.ram[96+x]);
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
y=(u8)(a);
Return();goto dispatch;
Laac1:; /* sta zp */
qbert.zp[6]=a;
a=(u8)(qbert.ram[128+x]);
qbert.zp[4]=a;
a=(u8)(qbert.ram[96+x]);
qbert.zp[5]=a;
a=(u8)(qbert.zp[6]);
qbert.zp[(u8)(97+x)]=a;
Push(170);Push(211);goto Lc4e3;
Laad4:; /* lda abx */
a=(u8)(qbert.ram[96+x]);
qbert.ram[32+x]=a;
a=(u8)(qbert.zp[4]);
qbert.ram[128+x]=a;
a=(u8)(qbert.zp[5]);
qbert.ram[96+x]=a;
Return();goto dispatch;
Laae5:; /* lda zp */
a=(u8)(qbert.zp[27]);
value=a;c=value&1;value=(u8)(value>>1);a=value;
if(c)goto Laaed;
value=(u8)(qbert.ram[96+x]-1);qbert.ram[96+x]=value;
Laaed:; /* lda abx */
a=(u8)(qbert.ram[96+x]);
c=1;
value=12^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[7]=a;
Return();goto dispatch;
Lb123:; /* ldx imm */
x=(u8)(2);
qbert.ram[513]=x;
a=({u8 nv=(qbert.zp[135]);z=!nv;nv;});
if(!z)goto Lb149;
a=({u8 nv=(qbert.ram[554]);z=!nv;nv;});
if(!z)goto Lb15b;
Lb131:; /* lda abx */
a=(u8)(qbert.ram[0+x]);
value=1;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lb13b;
Push(177);Push(58);goto Lb17e;
Lb13b:; /* inx imp */
x=(u8)(x+1);
qbert.ram[513]=x;
value=9;c=x>=value;
if(!c)goto Lb131;
x=(u8)(2);
qbert.ram[513]=x;
Return();goto dispatch;
Lb149:; /* ldx imm */
x=(u8)(2);
qbert.ram[513]=x;
Lb14e:; /* jsr abs */
Push(177);Push(80);goto Lb6c0;
Lb151:; /* inx imp */
x=(u8)(x+1);
value=9;c=x>=value;
if(!c)goto Lb14e;
a=(u8)(0);
qbert.zp[135]=a;
Return();goto dispatch;
Lb15b:; /* lda zp */
a=(u8)(qbert.zp[27]);
a=({u8 nv=(a&3);z=!nv;nv;});
if(!z)goto Lb17d;
y=(u8)(qbert.zp[73]);
value=(u8)(qbert.ram[554]+1);qbert.ram[554]=value;
a=(u8)(qbert.ram[554]);
c=1;
value=NesRead((u16)(47122+y))^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=({u8 nv=(tmp);z=!nv;nv;});
if(z)goto Lb178;
value=246;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lb17d;
a=(u8)(26);
goto Lcbc3;
Lb178:; /* lda imm */
a=(u8)(0);
qbert.ram[554]=a;
Lb17d:; /* rts imp */
Return();goto dispatch;
Lb17e:; /* ldy zp */
y=(u8)(qbert.zp[82]);
a=(u8)(NesRead((u16)(2008+y)));
value=10;c=a>=value;
if(!c)goto Lb189;
a=(u8)(8);
Lb189:; /* sta zp */
qbert.zp[11]=a;
y=(u8)(a);
a=(u8)(NesRead((u16)(47482+y)));
qbert.ram[986]=a;
a=(u8)(qbert.zp[11]);
y=(u8)(a);
a=(u8)(NesRead((u16)(47507+y)));
qbert.ram[84]=a;
a=(u8)(qbert.ram[529+x]);
Push(177);Push(160);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45472+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45473)/2)){case 0:goto Lb1b3;case 1:goto Lb1c3;case 2:goto Lb1e3;case 3:goto Lb1f3;case 4:goto Lb203;case 5:goto Lb213;case 6:goto Lb223;case 7:goto Lb233;case 8:goto Lb1d3;default:pc=45470;goto fault;}
Lb1b3:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(177);Push(184);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45496+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45497)/2)){case 0:goto Lb31e;case 1:goto Lb243;case 2:goto Lb4d7;case 3:goto Lb4e7;case 4:goto Lb665;default:pc=45494;goto fault;}
Lb1c3:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(177);Push(200);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45512+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45513)/2)){case 0:goto Lb31e;case 1:goto Lb267;case 2:goto Lb39e;case 3:goto Lb4f3;case 4:goto Lb665;default:pc=45510;goto fault;}
Lb1d3:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(177);Push(216);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45528+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45529)/2)){case 0:goto Lb37f;case 1:goto Lb267;case 2:goto Lb39e;case 3:goto Lb4f3;case 4:goto Lb665;default:pc=45526;goto fault;}
Lb1e3:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(177);Push(232);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45544+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45545)/2)){case 0:goto Lb2de;case 1:goto Lb272;case 2:goto Lb446;case 3:goto Lb4f3;case 4:goto Lb665;default:pc=45542;goto fault;}
Lb1f3:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(177);Push(248);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45560+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45561)/2)){case 0:goto Lb2b9;case 1:goto Lb27d;case 2:goto Lb446;case 3:goto Lb4f3;case 4:goto Lb665;default:pc=45558;goto fault;}
Lb203:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(178);Push(8);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45576+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45577)/2)){case 0:goto Lb2b9;case 1:goto Lb28d;case 2:goto Lb446;case 3:goto Lb4f3;case 4:goto Lb665;default:pc=45574;goto fault;}
Lb213:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(178);Push(24);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45592+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45593)/2)){case 0:goto Lb310;case 1:goto Lb29d;case 2:goto Lb499;case 3:goto Lb526;case 4:goto Lb701;default:pc=45590;goto fault;}
Lb223:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(178);Push(40);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45608+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45609)/2)){case 0:goto Lb310;case 1:goto Lb2a8;case 2:goto Lb4b8;case 3:goto Lb526;case 4:goto Lb701;default:pc=45606;goto fault;}
Lb233:; /* lda abx */
a=(u8)(qbert.ram[537+x]);
Push(178);Push(56);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(45624+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-45625)/2)){case 0:goto Lb2f7;case 1:goto Lb2b3;case 2:goto Lb404;case 3:goto Lb4f3;case 4:goto Lb665;default:pc=45622;goto fault;}
Lb243:; /* lda abx */
a=(u8)(qbert.ram[96+x]);
qbert.ram[550]=a;
value=199;c=a>=value;
if(c)goto Lb250;
goto Lb25c;
Lb250:; /* lda imm */
a=(u8)(14);
Push(178);Push(84);goto Lcbc3;
Lb255:; /* lda imm */
a=(u8)(39);
qbert.zp[(u8)(121+x)]=a;
goto Lb261;
Lb25c:; /* lda imm */
a=(u8)(8);
Push(178);Push(96);goto Lcbc3;
Lb261:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb267:; /* lda imm */
a=(u8)(7);
Push(178);Push(107);goto Lcbc3;
Lb26c:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb272:; /* lda imm */
a=(u8)(11);
Push(178);Push(118);goto Lcbc3;
Lb277:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb27d:; /* lda imm */
a=(u8)(10);
Push(178);Push(129);goto Lcbc3;
Lb282:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(97+x)]);
Push(178);Push(134);goto Lbefb;
Lb287:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb28d:; /* lda imm */
a=(u8)(9);
Push(178);Push(145);goto Lcbc3;
Lb292:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(97+x)]);
Push(178);Push(150);goto Lbefb;
Lb297:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb29d:; /* lda imm */
a=(u8)(5);
Push(178);Push(161);goto Lcbc3;
Lb2a2:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb2a8:; /* lda imm */
a=(u8)(6);
Push(178);Push(172);goto Lcbc3;
Lb2ad:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb2b3:; /* lda imm */
a=(u8)(2);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb2b9:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(97+x)]);
value=63;c=a>=value;
if(c)goto Lb2d8;
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47266+y)));
c=1;
value=qbert.ram[986]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[(u8)(121+x)]=a;
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47230+y)));
c=0;
value=qbert.ram[84];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[(u8)(87+x)]=a;
goto Lb334;
Lb2d8:; /* lda imm */
a=(u8)(4);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb2de:; /* ldy zp */
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47338+y)));
c=1;
value=qbert.ram[986]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[(u8)(121+x)]=a;
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47302+y)));
c=0;
value=qbert.ram[84];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[(u8)(87+x)]=a;
goto Lb334;
Lb2f7:; /* ldy zp */
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47410+y)));
c=1;
value=qbert.ram[986]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[(u8)(121+x)]=a;
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47374+y)));
c=0;
value=qbert.ram[84];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[(u8)(87+x)]=a;
goto Lb334;
Lb310:; /* ldy zp */
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47446+y)));
c=1;
value=qbert.ram[986]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[(u8)(121+x)]=a;
goto Lb334;
Lb31e:; /* ldy zp */
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47194+y)));
c=1;
value=qbert.ram[986]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[(u8)(121+x)]=a;
y=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(47158+y)));
c=0;
value=qbert.ram[84];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[(u8)(87+x)]=a;
Lb334:; /* lda imm */
a=(u8)(1);
qbert.ram[537+x]=a;
a=(u8)(0);
qbert.ram[160+x]=a;
a=(u8)(qbert.ram[529+x]);
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb352;
value=6;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb352;
a=(u8)(qbert.zp[(u8)(97+x)]);
Push(179);Push(77);goto Lc4e3;
Lb34e:; /* jsr abs */
Push(179);Push(80);goto Lb73d;
Lb351:; /* rts imp */
Return();goto dispatch;
Lb352:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb35f;
value=6;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb36f;
goto Lb34e;
Lb35f:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
qbert.zp[18]=a;
a=(u8)(3);
qbert.zp[(u8)(107+x)]=a;
Push(179);Push(105);goto Lb73d;
Lb36a:; /* lda zp */
a=(u8)(qbert.zp[18]);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb36f:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
qbert.zp[18]=a;
a=(u8)(4);
qbert.zp[(u8)(107+x)]=a;
Push(179);Push(121);goto Lb73d;
Lb37a:; /* lda zp */
a=(u8)(qbert.zp[18]);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb37f:; /* ldy zp */
y=(u8)(qbert.zp[73]);
c=1;
value=qbert.ram[986]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
a=(u8)(NesRead((u16)(47194+y)));
c=0;
value=3;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[(u8)(121+x)]=a;
y=(u8)(qbert.zp[73]);
c=0;
value=qbert.ram[84];tmp=(u16)a+value+c;a=(u8)(tmp);
a=(u8)(NesRead((u16)(47158+y)));
c=1;
value=4^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[(u8)(87+x)]=a;
goto Lb334;
Lb39e:; /* ldy zp */
y=(u8)(qbert.zp[73]);
a=({u8 nv=(NesRead((u16)(47086+y)));z=!nv;nv;});
if(z)goto Lb3b0;
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=a;c=value&1;value=(u8)(value>>1);a=value;
if(c)goto Lb3b0;
goto Lb482;
Lb3b0:; /* dec zpx */
value=({u8 nv=(qbert.zp[(u8)(121+x)]-1);z=!nv;nv;});qbert.zp[(u8)(121+x)]=value;
if(z)goto Lb3ca;
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
c=0;
value=qbert.zp[(u8)(0+x)];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=128;c=a>=value;
if(c)goto Lb3c5;
a=(u8)(4);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb3c5:; /* lda imm */
a=(u8)(3);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb3ca:; /* lda imm */
a=(u8)(3);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb3d0:; /* dec zpx */
value=({u8 nv=(qbert.zp[(u8)(121+x)]-1);z=!nv;nv;});qbert.zp[(u8)(121+x)]=value;
if(z)goto Lb401;
a=(u8)(qbert.zp[82]);
y=(u8)(a);
a=(u8)(qbert.ram[128+x]);
value=qbert.ram[128+y];c=a>=value;
if(!c)goto Lb3f0;
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
c=0;
value=qbert.zp[(u8)(0+x)];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
a=({u8 nv=(a&3);z=!nv;nv;});
if(z)goto Lb3fc;
Lb3eb:; /* lda imm */
a=(u8)(4);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb3f0:; /* lda zp */
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
c=0;
value=qbert.zp[(u8)(0+x)];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
a=({u8 nv=(a&3);z=!nv;nv;});
if(z)goto Lb3eb;
Lb3fc:; /* lda imm */
a=(u8)(3);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb401:; /* jmp abs */
goto Lb3ca;
Lb404:; /* dec zpx */
value=({u8 nv=(qbert.zp[(u8)(121+x)]-1);z=!nv;nv;});qbert.zp[(u8)(121+x)]=value;
if(z)goto Lb43c;
a=(u8)(qbert.zp[82]);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
y=(u8)(a);
a=(u8)(qbert.ram[128+x]);
c=1;
value=qbert.ram[240+y]^255;tmp=(u16)a+value+c;c=tmp>255;a=(u8)(tmp);
if(c)goto Lb429;
a=(u8)(qbert.ram[96+x]);
c=1;
value=qbert.ram[192+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(!c)goto Lb424;
a=(u8)(1);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb424:; /* lda imm */
a=(u8)(4);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb429:; /* lda abx */
a=(u8)(qbert.ram[96+x]);
c=1;
value=qbert.ram[192+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(!c)goto Lb437;
a=(u8)(2);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb437:; /* lda imm */
a=(u8)(3);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb43c:; /* lda imm */
a=(u8)(3);
qbert.ram[537+x]=a;
a=(u8)(15);
goto Lcbc3;
Lb446:; /* lda zp */
a=(u8)(qbert.zp[82]);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
y=(u8)(a);
a=(u8)(qbert.ram[96+x]);
c=1;
value=qbert.ram[192+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lb47f;
Push(180);Push(86);goto Lb3d0;
Lb457:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=3;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb46e;
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
c=0;
value=qbert.zp[(u8)(0+x)];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
a=({u8 nv=(a&1);z=!nv;nv;});
if(z)goto Lb47a;
Lb469:; /* lda imm */
a=(u8)(3);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb46e:; /* lda zp */
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
c=0;
value=qbert.zp[(u8)(0+x)];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
a=({u8 nv=(a&1);z=!nv;nv;});
if(z)goto Lb469;
Lb47a:; /* lda imm */
a=(u8)(4);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb47f:; /* jmp abs */
goto Lb3b0;
Lb482:; /* lda zp */
a=(u8)(qbert.zp[82]);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
y=(u8)(a);
a=(u8)(qbert.ram[96+x]);
c=0;
value=72;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.ram[192+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(!c)goto Lb496;
goto Lb3b0;
Lb496:; /* jmp abs */
goto Lb3d0;
Lb499:; /* dec zpx */
value=({u8 nv=(qbert.zp[(u8)(121+x)]-1);z=!nv;nv;});qbert.zp[(u8)(121+x)]=value;
if(!z)goto Lb4b7;
a=(u8)(3);
qbert.ram[537+x]=a;
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
c=0;
value=qbert.zp[(u8)(0+x)];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=128;c=a>=value;
if(c)goto Lb4b3;
a=(u8)(6);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb4b3:; /* lda imm */
a=(u8)(1);
qbert.zp[(u8)(107+x)]=a;
Lb4b7:; /* rts imp */
Return();goto dispatch;
Lb4b8:; /* dec zpx */
value=({u8 nv=(qbert.zp[(u8)(121+x)]-1);z=!nv;nv;});qbert.zp[(u8)(121+x)]=value;
if(!z)goto Lb4d6;
a=(u8)(3);
qbert.ram[537+x]=a;
a=(u8)(qbert.zp[60]);
c=0;
value=qbert.zp[61];tmp=(u16)a+value+c;a=(u8)(tmp);
c=0;
value=qbert.zp[(u8)(0+x)];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=128;c=a>=value;
if(c)goto Lb4d2;
a=(u8)(5);
qbert.zp[(u8)(107+x)]=a;
Return();goto dispatch;
Lb4d2:; /* lda imm */
a=(u8)(2);
qbert.zp[(u8)(107+x)]=a;
Lb4d6:; /* rts imp */
Return();goto dispatch;
Lb4d7:; /* lda abx */
a=(u8)(qbert.ram[96+x]);
qbert.ram[550]=a;
value=199;c=a>=value;
if(c)goto Lb4e4;
goto Lb482;
Lb4e4:; /* jmp abs */
goto Lb404;
Lb4e7:; /* lda abx */
a=(u8)(qbert.ram[96+x]);
value=200;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lb4f3;
a=(u8)(7);
qbert.ram[529+x]=a;
Lb4f3:; /* jsr abs */
Push(180);Push(245);goto La8c1;
Lb4f6:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(97+x)]);
qbert.zp[13]=x;
y=(u8)(qbert.zp[13]);
Push(180);Push(254);goto Lc4ff;
Lb4ff:; /* bcc rel */
if(!c)goto Lb51d;
x=(u8)(qbert.zp[13]);
a=(u8)(0);
qbert.ram[537+x]=a;
qbert.ram[160+x]=a;
y=(u8)(qbert.zp[13]);
x=(u8)(qbert.zp[(u8)(107+y)]);
Push(181);Push(17);goto Lc2f7;
Lb512:; /* beq rel */
if(z)goto Lb51e;
x=(u8)(qbert.zp[13]);
qbert.zp[(u8)(97+x)]=y;
a=(u8)(qbert.zp[(u8)(97+x)]);
Push(181);Push(28);goto Lc4e3;
Lb51d:; /* rts imp */
Return();goto dispatch;
Lb51e:; /* ldx zp */
x=(u8)(qbert.zp[13]);
a=(u8)(4);
qbert.ram[537+x]=a;
Return();goto dispatch;
Lb526:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb548;
value=6;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb536;
Push(181);Push(50);goto La8c1;
Lb533:; /* jmp abs */
goto Lb557;
Lb536:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
qbert.zp[18]=a;
a=(u8)(3);
qbert.zp[(u8)(107+x)]=a;
Push(181);Push(64);goto La8c1;
Lb541:; /* lda zp */
a=(u8)(qbert.zp[18]);
qbert.zp[(u8)(107+x)]=a;
goto Lb557;
Lb548:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
qbert.zp[18]=a;
a=(u8)(4);
qbert.zp[(u8)(107+x)]=a;
Push(181);Push(82);goto La8c1;
Lb553:; /* lda zp */
a=(u8)(qbert.zp[18]);
qbert.zp[(u8)(107+x)]=a;
Lb557:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=4;c=a>=value;
if(c)goto Lb5bc;
value=2;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb581;
a=(u8)(qbert.ram[160+x]);
y=(u8)(a);
a=(u8)(NesRead((u16)(47008+y)));
a=(u8)(a^255);
c=0;
value=qbert.ram[128+x];tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.ram[128+x]=a;
value=(u8)(qbert.ram[128+x]+1);qbert.ram[128+x]=value;
a=(u8)(qbert.ram[96+x]);
c=0;
value=NesRead((u16)(46966+y));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.ram[96+x]=a;
goto Lb599;
Lb581:; /* lda abx */
a=(u8)(qbert.ram[160+x]);
y=(u8)(a);
a=(u8)(qbert.ram[128+x]);
c=0;
value=NesRead((u16)(47008+y));tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.ram[128+x]=a;
a=(u8)(qbert.ram[96+x]);
c=0;
value=NesRead((u16)(46966+y));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.ram[96+x]=a;
Lb599:; /* inc abx */
value=(u8)(qbert.ram[160+x]+1);qbert.ram[160+x]=value;
a=(u8)(qbert.ram[160+x]);
value=21;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lb5b0;
Push(181);Push(165);goto Lb61d;
Lb5a6:; /* bcs rel */
if(c)goto Lb5b1;
a=(u8)(0);
qbert.ram[537+x]=a;
qbert.ram[160+x]=a;
Lb5b0:; /* rts imp */
Return();goto dispatch;
Lb5b1:; /* lda imm */
a=(u8)(4);
qbert.ram[537+x]=a;
a=(u8)(0);
qbert.ram[160+x]=a;
Return();goto dispatch;
Lb5bc:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=6;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb5e2;
a=(u8)(qbert.ram[160+x]);
y=(u8)(a);
a=(u8)(NesRead((u16)(47029+y)));
a=(u8)(a^255);
c=0;
value=qbert.ram[128+x];tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.ram[128+x]=a;
value=(u8)(qbert.ram[128+x]+1);qbert.ram[128+x]=value;
a=(u8)(qbert.ram[96+x]);
c=0;
value=NesRead((u16)(46987+y));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.ram[96+x]=a;
goto Lb5fa;
Lb5e2:; /* lda abx */
a=(u8)(qbert.ram[160+x]);
y=(u8)(a);
a=(u8)(qbert.ram[128+x]);
c=0;
value=NesRead((u16)(47029+y));tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.ram[128+x]=a;
a=(u8)(qbert.ram[96+x]);
c=0;
value=NesRead((u16)(46987+y));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.ram[96+x]=a;
Lb5fa:; /* inc abx */
value=(u8)(qbert.ram[160+x]+1);qbert.ram[160+x]=value;
a=(u8)(qbert.ram[160+x]);
value=21;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lb611;
Push(182);Push(6);goto Lb63c;
Lb607:; /* bcs rel */
if(c)goto Lb612;
a=(u8)(0);
qbert.ram[537+x]=a;
qbert.ram[160+x]=a;
Lb611:; /* rts imp */
Return();goto dispatch;
Lb612:; /* lda imm */
a=(u8)(4);
qbert.ram[537+x]=a;
a=(u8)(0);
qbert.ram[160+x]=a;
Return();goto dispatch;
Lb61d:; /* txa imp */
a=(u8)(x);
Push(a);
y=(u8)(a);
x=(u8)(qbert.zp[(u8)(107+y)]);
Push(182);Push(36);goto Lc2f7;
Lb625:; /* beq rel */
if(z)goto Lb638;
a=NZ(Pull());
x=(u8)(a);
qbert.zp[(u8)(97+x)]=y;
value=56;c=y>=value;
if(c)goto Lb63a;
a=(u8)(qbert.ram[96+x]);
value=48;c=a>=value;
if(!c)goto Lb638;
c=0;
Return();goto dispatch;
Lb638:; /* pla imp */
a=NZ(Pull());
x=(u8)(a);
Lb63a:; /* sec imp */
c=1;
Return();goto dispatch;
Lb63c:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb65e;
a=(u8)(qbert.zp[(u8)(97+x)]);
value=(u8)(qbert.zp[(u8)(97+x)]+1);qbert.zp[(u8)(97+x)]=value;
Lb646:; /* eor zpx */
a=(u8)(a^qbert.zp[(u8)(97+x)]);
a=({u8 nv=(a&8);z=!nv;nv;});
if(!z)goto Lb65c;
a=(u8)(qbert.zp[(u8)(97+x)]);
y=(u8)(a);
a=({u8 nv=(qbert.ram[768+y]);n=nv>>7;nv;});
if(!n)goto Lb65c;
a=(u8)(qbert.zp[(u8)(97+x)]);
value=56;c=a>=value;
if(c)goto Lb65c;
c=0;
Return();goto dispatch;
Lb65c:; /* sec imp */
c=1;
Return();goto dispatch;
Lb65e:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(97+x)]);
value=(u8)(qbert.zp[(u8)(97+x)]-1);qbert.zp[(u8)(97+x)]=value;
goto Lb646;
Lb665:; /* ldy zpx */
y=({u8 nv=(qbert.zp[(u8)(97+x)]);z=!nv;nv;});
if(z)goto Lb670;
a=(u8)(qbert.ram[96+x]);
value=248;c=a>=value;
if(c)goto Lb6c0;
Lb670:; /* lda abx */
a=(u8)(qbert.ram[529+x]);
value=7;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb67a;
goto Lb6f6;
Lb67a:; /* lda imm */
a=(u8)(0);
qbert.ram[548]=a;
a=(u8)(qbert.ram[64+x]);
value=a;value=(u8)(value<<1);a=value;
value=a;value=({u8 nv=(value<<1);n=nv>>7;nv;});a=value;
if(n)goto Lb69d;
qbert.zp[11]=x;
a=(u8)(80);
qbert.zp[1]=a;
a=(u8)(0);
qbert.zp[2]=a;
Push(182);Push(146);goto L8290;
Lb693:; /* ldx zp */
x=(u8)(qbert.zp[11]);
a=(u8)(175);
qbert.ram[160+x]=a;
Push(182);Push(156);goto Lc451;
Lb69d:; /* inc abx */
value=(u8)(qbert.ram[160+x]+1);qbert.ram[160+x]=value;
y=(u8)(qbert.ram[160+x]);
c=0;
a=(u8)(qbert.ram[96+x]);
value=NesRead((u16)(51595+y));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lb6b4;
value=248;c=a>=value;
if(c)goto Lb6b4;
qbert.ram[96+x]=a;
Return();goto dispatch;
Lb6b4:; /* lda imm */
a=(u8)(1);
qbert.zp[135]=a;
a=(u8)(0);
qbert.ram[550]=a;
Push(182);Push(191);goto Lc448;
Lb6c0:; /* lda imm */
a=(u8)(0);
qbert.ram[0+x]=a;
qbert.ram[16+x]=a;
qbert.ram[96+x]=a;
qbert.ram[128+x]=a;
qbert.ram[64+x]=a;
qbert.ram[537+x]=a;
a=({u8 nv=(qbert.ram[529+x]);z=!nv;nv;});
if(z)goto Lb6dd;
value=7;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lb6f0;
Lb6dd:; /* ldy zp */
y=(u8)(qbert.zp[82]);
a=(u8)(0);
qbert.ram[550]=a;
a=(u8)(NesRead((u16)(83+y)));
value=12;c=a>=value;
if(!c)goto Lb6f0;
a=(u8)(1);
qbert.zp[135]=a;
Return();goto dispatch;
Lb6f0:; /* lda imm */
a=(u8)(0);
qbert.ram[548]=a;
Return();goto dispatch;
Lb6f6:; /* inc abx */
value=(u8)(qbert.ram[96+x]+1);qbert.ram[96+x]=value;
value=(u8)(qbert.ram[96+x]+1);qbert.ram[96+x]=value;
value=248;c=a>=value;
if(c)goto Lb6c0;
Return();goto dispatch;
Lb701:; /* lda abx */
a=(u8)(qbert.ram[128+x]);
value=16;c=a>=value;
if(!c)goto Lb735;
value=240;c=a>=value;
if(c)goto Lb735;
a=(u8)(qbert.ram[96+x]);
value=48;c=a>=value;
if(!c)goto Lb735;
value=(u8)(qbert.ram[160+x]+1);qbert.ram[160+x]=value;
a=(u8)(qbert.ram[160+x]);
value=46;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb735;
value=(u8)(qbert.ram[96+x]-1);qbert.ram[96+x]=value;
a=(u8)(qbert.ram[529+x]);
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lb72e;
value=(u8)(qbert.ram[128+x]-1);qbert.ram[128+x]=value;
value=(u8)(qbert.ram[128+x]-1);qbert.ram[128+x]=value;
Return();goto dispatch;
Lb72e:; /* inc abx */
value=(u8)(qbert.ram[128+x]+1);qbert.ram[128+x]=value;
value=(u8)(qbert.ram[128+x]+1);qbert.ram[128+x]=value;
Return();goto dispatch;
Lb735:; /* lda imm */
a=(u8)(0);
qbert.ram[160+x]=a;
goto Lb6c0;
Lb73d:; /* ldy zpx */
y=(u8)(qbert.zp[(u8)(107+x)]);
y=(u8)(y-1);
qbert.zp[10]=y;
a=(u8)(qbert.ram[529+x]);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
c=0;
value=qbert.zp[10];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
y=(u8)(a);
a=(u8)(NesRead((u16)(47050+y)));
qbert.ram[16+x]=a;
Return();goto dispatch;
Lb9c3:; if(qbert.invulnerable[qbert.zp[0x52]&1]){Return();goto dispatch;} /* lda zp */
a=({u8 nv=(qbert.zp[134]);z=!nv;nv;});
if(!z)goto Lba08;
y=(u8)(qbert.zp[82]);
a=(u8)(NesRead((u16)(83+y)));
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba08;
value=6;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba08;
x=(u8)(2);
qbert.ram[513]=x;
Lb9d9:; /* lda abs */
a=({u8 nv=(qbert.ram[554]);z=!nv;nv;});
if(!z)goto Lba08;
a=(u8)(qbert.ram[0+x]);
a=({u8 nv=(a&29);z=!nv;nv;});
if(z)goto Lba00;
Push(185);Push(231);goto Lba3c;
Lb9e8:; /* bcc rel */
if(!c)goto Lba00;
a=(u8)(qbert.ram[529+x]);
value=2;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba09;
value=3;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba2a;
value=4;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba2a;
Push(185);Push(251);goto Lb6c0;
Lb9fc:; /* lda imm */
a=(u8)(1);
qbert.zp[134]=a;
Lba00:; /* inx imp */
x=(u8)(x+1);
qbert.ram[513]=x;
value=9;c=x>=value;
if(!c)goto Lb9d9;
Lba08:; /* rts imp */
Return();goto dispatch;
Lba09:; /* lda imm */
a=(u8)(1);
qbert.ram[554]=a;
qbert.zp[18]=x;
a=(u8)(16);
qbert.zp[1]=a;
a=(u8)(0);
qbert.zp[2]=a;
Push(186);Push(26);goto L8290;
Lba1b:; /* ldx zp */
x=(u8)(qbert.zp[18]);
a=(u8)(0);
Push(186);Push(33);goto Lcbc3;
Lba22:; /* lda imm */
a=(u8)(25);
Push(186);Push(38);goto Lcbc3;
Lba27:; /* jmp abs */
goto Lb6c0;
Lba2a:; /* stx zp */
qbert.zp[18]=x;
a=(u8)(48);
qbert.zp[1]=a;
a=(u8)(0);
qbert.zp[2]=a;
Push(186);Push(54);goto L8290;
Lba37:; /* ldx zp */
x=(u8)(qbert.zp[18]);
goto Lb6c0;
Lba3c:; /* lda abx */
a=(u8)(qbert.ram[529+x]);
value=2;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba8e;
value=3;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba8e;
value=4;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lba8e;
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lba52;
goto Lbac3;
Lba52:; /* cmp imm */
value=6;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lba59;
goto Lbac3;
Lba59:; /* stx zp */
qbert.zp[16]=x;
x=(u8)(qbert.zp[82]);
y=(u8)(qbert.zp[16]);
a=(u8)(qbert.ram[128+x]);
c=1;
value=qbert.ram[128+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lba6d;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lba6d:; /* cmp imm */
value=2;c=a>=value;
if(c)goto Lba8a;
a=(u8)(qbert.ram[96+x]);
c=1;
value=253^255;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.ram[96+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lba82;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lba82:; /* cmp imm */
value=4;c=a>=value;
if(c)goto Lba8a;
Lba86:; /* ldx zp */
x=(u8)(qbert.zp[16]);
c=1;
Return();goto dispatch;
Lba8a:; /* ldx zp */
x=(u8)(qbert.zp[16]);
c=0;
Return();goto dispatch;
Lba8e:; /* stx zp */
qbert.zp[16]=x;
x=(u8)(qbert.zp[82]);
y=(u8)(qbert.zp[16]);
a=(u8)(qbert.ram[128+x]);
c=1;
value=qbert.ram[128+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbaa2;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbaa2:; /* cmp imm */
value=5;c=a>=value;
if(c)goto Lbabf;
a=(u8)(qbert.ram[96+x]);
c=1;
value=255^255;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.ram[96+y]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbab7;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbab7:; /* cmp imm */
value=6;c=a>=value;
if(c)goto Lbabf;
x=(u8)(qbert.zp[16]);
c=1;
Return();goto dispatch;
Lbabf:; /* ldx zp */
x=(u8)(qbert.zp[16]);
c=0;
Return();goto dispatch;
Lbac3:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=1;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lbacc;
goto Lbba0;
Lbacc:; /* cmp imm */
value=2;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lbad3;
goto Lbb5e;
Lbad3:; /* cmp imm */
value=5;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lbada;
goto Lbb1c;
Lbada:; /* stx zp */
qbert.zp[16]=x;
x=(u8)(qbert.zp[82]);
y=(u8)(qbert.zp[16]);
a=(u8)(qbert.ram[128+x]);
qbert.zp[18]=a;
a=(u8)(qbert.ram[128+y]);
c=0;
value=248;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbaf5;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbaf5:; /* cmp imm */
value=3;c=a>=value;
if(c)goto Lbb18;
a=(u8)(qbert.ram[96+x]);
c=0;
value=252;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[18]=a;
a=(u8)(qbert.ram[96+y]);
c=0;
value=8;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbb11;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbb11:; /* cmp imm */
value=2;c=a>=value;
if(c)goto Lbb18;
goto Lba86;
Lbb18:; /* ldx zp */
x=(u8)(qbert.zp[16]);
c=0;
Return();goto dispatch;
Lbb1c:; /* stx zp */
qbert.zp[16]=x;
x=(u8)(qbert.zp[82]);
y=(u8)(qbert.zp[16]);
a=(u8)(qbert.ram[128+x]);
qbert.zp[18]=a;
a=(u8)(qbert.ram[128+y]);
c=0;
value=8;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbb37;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbb37:; /* cmp imm */
value=3;c=a>=value;
if(c)goto Lbb5a;
a=(u8)(qbert.ram[96+x]);
c=0;
value=252;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[18]=a;
a=(u8)(qbert.ram[96+y]);
c=0;
value=8;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbb53;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbb53:; /* cmp imm */
value=2;c=a>=value;
if(c)goto Lbb5a;
goto Lba86;
Lbb5a:; /* ldx zp */
x=(u8)(qbert.zp[16]);
c=0;
Return();goto dispatch;
Lbb5e:; /* stx zp */
qbert.zp[16]=x;
x=(u8)(qbert.zp[82]);
y=(u8)(qbert.zp[16]);
a=(u8)(qbert.ram[128+x]);
qbert.zp[18]=a;
a=(u8)(qbert.ram[128+y]);
c=0;
value=9;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbb79;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbb79:; /* cmp imm */
value=3;c=a>=value;
if(c)goto Lbb9c;
a=(u8)(qbert.ram[96+x]);
c=0;
value=251;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[18]=a;
a=(u8)(qbert.ram[96+y]);
c=0;
value=8;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbb95;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbb95:; /* cmp imm */
value=2;c=a>=value;
if(c)goto Lbb9c;
goto Lba86;
Lbb9c:; /* ldx zp */
x=(u8)(qbert.zp[16]);
c=0;
Return();goto dispatch;
Lbba0:; /* stx zp */
qbert.zp[16]=x;
x=(u8)(qbert.zp[82]);
y=(u8)(qbert.zp[16]);
a=(u8)(qbert.ram[128+x]);
qbert.zp[18]=a;
a=(u8)(qbert.ram[128+y]);
c=0;
value=248;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbbbb;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbbbb:; /* cmp imm */
value=3;c=a>=value;
if(c)goto Lbbde;
a=(u8)(qbert.ram[96+x]);
c=0;
value=248;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[18]=a;
a=(u8)(qbert.ram[96+y]);
c=0;
value=4;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=qbert.zp[18]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lbbd7;
a=(u8)(a^255);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Lbbd7:; /* cmp imm */
value=2;c=a>=value;
if(c)goto Lbbde;
goto Lba86;
Lbbde:; /* ldx zp */
x=(u8)(qbert.zp[16]);
c=0;
Return();goto dispatch;
Lbdcb:; /* lda zp */
a=(u8)(qbert.zp[0]);
a=({u8 nv=(a&8);z=!nv;nv;});
if(z)goto Lbdd5;
a=({u8 nv=(248);z=!nv;nv;});
if(!z)goto Lbe01;
Lbdd5:; /* lda imm */
a=({u8 nv=(247);z=!nv;nv;});
if(!z)goto Lbe01;
Lbdd9:; /* lda zp */
a=(u8)(qbert.zp[0]);
a=({u8 nv=(a&8);z=!nv;nv;});
if(z)goto Lbde3;
a=({u8 nv=(249);z=!nv;nv;});
if(!z)goto Lbe01;
Lbde3:; /* lda imm */
a=({u8 nv=(248);z=!nv;nv;});
if(!z)goto Lbe01;
Lbde7:; /* lda zp */
a=(u8)(qbert.zp[0]);
a=({u8 nv=(a&8);z=!nv;nv;});
if(z)goto Lbdf1;
a=({u8 nv=(8);z=!nv;nv;});
if(!z)goto Lbe01;
Lbdf1:; /* lda imm */
a=({u8 nv=(7);z=!nv;nv;});
if(!z)goto Lbe01;
Lbdf5:; /* lda zp */
a=(u8)(qbert.zp[0]);
a=({u8 nv=(a&8);z=!nv;nv;});
if(z)goto Lbdff;
a=({u8 nv=(9);z=!nv;nv;});
if(!z)goto Lbe01;
Lbdff:; /* lda imm */
a=({u8 nv=(8);z=!nv;nv;});
Lbe01:; /* sta zp */
qbert.zp[4]=a;
if(!z)goto Lbe05;
Lbe05:; /* lda zp */
a=(u8)(qbert.zp[0]);
c=0;
value=qbert.zp[4];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
y=(u8)(a);
value=56;c=a>=value;
if(c)goto Lbe19;
a=(u8)(a^qbert.zp[0]);
a=({u8 nv=(a&8);z=!nv;nv;});
if(z)goto Lbe19;
a=({u8 nv=(qbert.ram[768+y]);z=!nv;nv;});
Return();goto dispatch;
Lbe19:; /* lda imm */
a=({u8 nv=(0);z=!nv;nv;});
Return();goto dispatch;
Lbefb:; /* sta zp */
qbert.zp[0]=a;
a=(u8)(qbert.zp[73]);
value=3;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lbf2f;
a=(u8)(qbert.zp[73]);
y=(u8)(a);
a=({u8 nv=(NesRead((u16)(49418+y)));z=!nv;nv;});
if(z)goto Lbf33;
value=1;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lbf38;
value=2;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lbf28;
value=3;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lbf2f;
y=(u8)(qbert.zp[0]);
a=(u8)(qbert.ram[768+y]);
a=(u8)(a&3);
value=2;c=a>=value;
if(c)goto Lbf43;
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
goto Lbf9b;
Lbf28:; /* lda imm */
a=(u8)(1);
Lbf2a:; /* ldy zp */
y=(u8)(qbert.zp[0]);
goto Lbf9b;
Lbf2f:; /* lda imm */
a=({u8 nv=(2);z=!nv;nv;});
if(!z)goto Lbf2a;
Lbf33:; /* lda zp */
a=(u8)(qbert.zp[0]);
goto Lbf7f;
Lbf38:; /* ldy zp */
y=(u8)(qbert.zp[0]);
a=(u8)(qbert.ram[768+y]);
a=(u8)(a&3);
value=qbert.zp[140];({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lbf44;
Lbf43:; /* rts imp */
Return();goto dispatch;
Lbf44:; /* lda zp */
a=(u8)(qbert.zp[0]);
y=(u8)(a);
a=(u8)(qbert.ram[768+y]);
c=0;
value=1;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
a=(u8)(a&3);
qbert.zp[1]=a;
value=qbert.zp[140];c=a>=value;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lbf9b;
if(!c)goto Lbf9b;
a=({u8 nv=(qbert.zp[141]);z=!nv;nv;});
if(z)goto Lbf5f;
a=({u8 nv=(0);z=!nv;nv;});
if(z)goto Lbf61;
Lbf5f:; /* lda zp */
a=(u8)(qbert.zp[140]);
Lbf61:; /* ldy zp */
y=(u8)(qbert.zp[0]);
goto Lbf9b;
Lbf66:; /* sta zp */
qbert.zp[0]=a;
y=(u8)(a);
a=({u8 nv=(qbert.zp[144]);z=!nv;nv;});
if(!z)goto Lbf43;
a=(u8)(qbert.zp[73]);
value=3;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lbf82;
a=(u8)(qbert.ram[768+y]);
a=({u8 nv=(a&3);z=!nv;nv;});
if(z)goto Lbf82;
a=(u8)(0);
goto Lbf9b;
Lbf7f:; /* sta zp */
qbert.zp[0]=a;
y=(u8)(a);
Lbf82:; /* lda aby */
a=(u8)(qbert.ram[768+y]);
a=({u8 nv=(a&3);z=!nv;nv;});
if(!z)goto Lbf90;
a=({u8 nv=(qbert.zp[141]);z=!nv;nv;});
if(z)goto Lbf9b;
a=(u8)(qbert.ram[768+y]);
Lbf90:; /* sec imp */
c=1;
value=1^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
a=(u8)(a&3);
value=qbert.zp[140];c=a>=value;
if(!c)goto Lbf9b;
a=(u8)(qbert.zp[140]);
Lbf9b:; /* sta zp */
qbert.zp[1]=a;
a=(u8)(qbert.ram[768+y]);
a=(u8)(a&128);
a=(u8)(a|qbert.zp[1]);
qbert.ram[768+y]=a;
Push(191);Push(169);goto Lbfad;
Lbfaa:; /* jmp abs */
goto Lbfcb;
Lc12e:; /* ldy imm */
y=(u8)(55);
a=(u8)(0);
qbert.zp[0]=a;
Lc134:; /* lda aby */
a=({u8 nv=(qbert.ram[768+y]);n=nv>>7;nv;});
if(!n)goto Lc13f;
a=(u8)(a|qbert.zp[0]);
a=(u8)(a&3);
qbert.zp[0]=a;
Lc13f:; /* dey imp */
y=({u8 nv=(y-1);z=!nv;nv;});
if(!z)goto Lc134;
a=({u8 nv=(qbert.zp[0]);z=!nv;nv;});
Return();goto dispatch;
Lc145:; /* lda zp */
a=(u8)(qbert.zp[72]);
qbert.zp[82]=a;
x=(u8)(qbert.zp[73]);
y=(u8)(0);
qbert.zp[134]=y;
y=(u8)(qbert.zp[82]);
Lc151:; /* lda abx */
a=(u8)(NesRead((u16)(49577+x)));
NesWrite((u16)(87+y),a);
a=(u8)(0);
NesWrite((u16)(83+y),a);
a=(u8)(4);
NesWrite((u16)(97+y),a);
a=(u8)(128);
qbert.ram[128+y]=a;
a=(u8)(56);
qbert.ram[96+y]=a;
x=(u8)(qbert.zp[73]);
a=(u8)(NesRead((u16)(49613+x)));
NesWrite((u16)(119+y),a);
a=(u8)(4);
NesWrite((u16)(107+y),a);
y=(u8)(y+1);
value=2;({u8 nv=(y-value);z=!nv;nv;});
if(!z)goto Lc151;
x=(u8)(qbert.zp[82]);
Push(193);Push(129);goto Lc268;
Lc182:; /* jsr abs */
Push(193);Push(132);goto Lc196;
Lc185:; /* ldx imm */
x=(u8)(0);
y=(u8)(0);
Push(193);Push(139);goto Lc190;
Lc18c:; /* ldx imm */
x=(u8)(1);
y=(u8)(4);
Lc190:; /* jsr abs */
Push(193);Push(146);goto Lc243;
Lc193:; /* jmp abs */
goto Lc243;
Lc196:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(128);
qbert.ram[240]=a;
qbert.ram[244]=a;
a=(u8)(56);
qbert.ram[192]=a;
qbert.ram[196]=a;
Return();goto dispatch;
Lc1f1:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(qbert.zp[(u8)(83+x)]);
Push(193);Push(247);c=a>>7;a=NZ(a<<1);qbert.zp[3]=y;y=NZ(a);y=NZ(y+1);a=NZ(Pull());qbert.zp[0]=a;a=NZ(Pull());qbert.zp[1]=a;at=(u16)(49655+y);a=NZ(NesRom(at));qbert.zp[2]=a;y=NZ(y+1);a=NZ(NesRom(at+1));y=NZ(qbert.zp[3]);qbert.zp[3]=a;switch((u8)((at-49656)/2)){case 0:goto Lc216;case 1:goto Lc21f;case 2:goto Lc286;case 3:goto Lc28e;case 4:goto Lc2af;case 5:goto Lc356;case 6:goto Lc37d;case 7:goto Lc459;case 8:goto Lc286;case 9:goto Lc49d;case 10:goto Lc286;case 11:goto Lc42e;case 12:goto Lc583;case 13:goto Lc5fc;case 14:goto Lc66b;default:pc=49653;goto fault;}
Lc216:; /* jsr abs */
Push(194);Push(24);goto Lc4c4;
Lc219:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(97+x)]);
Push(194);Push(29);goto Lc4e3;
Lc21e:; /* rts imp */
Return();goto dispatch;
Lc21f:; /* jsr abs */
Push(194);Push(33);goto Lc268;
Lc222:; /* lda imm */
a=(u8)(0);
qbert.ram[160+x]=a;
a=(u8)(NesRead((u16)(2008+x)));
value=4;c=a>=value;
if(!c)goto Lc230;
a=(u8)(4);
Lc230:; /* sta zp */
qbert.zp[0]=a;
c=1;
a=(u8)(qbert.zp[(u8)(119+x)]);
value=qbert.zp[0]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[(u8)(121+x)]=a;
Lc239:; /* inc zpx */
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
Return();goto dispatch;
Lc23c:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(qbert.zp[82]);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
y=(u8)(a);
Lc243:; /* lda aby */
a=(u8)(qbert.ram[193+y]);
qbert.ram[194+y]=a;
a=(u8)(qbert.ram[192+y]);
qbert.ram[193+y]=a;
a=(u8)(qbert.ram[96+x]);
qbert.ram[192+y]=a;
a=(u8)(qbert.ram[241+y]);
qbert.ram[242+y]=a;
a=(u8)(qbert.ram[240+y]);
qbert.ram[241+y]=a;
a=(u8)(qbert.ram[128+x]);
qbert.ram[240+y]=a;
Return();goto dispatch;
Lc268:; /* jsr abs */
Push(194);Push(106);goto Lc272;
Lc26b:; /* lda aby */
a=(u8)(NesRead((u16)(49790+y)));
qbert.ram[16+x]=a;
Return();goto dispatch;
Lc272:; /* ldy zpx */
y=(u8)(qbert.zp[(u8)(107+x)]);
y=(u8)(y-1);
a=({u8 nv=(qbert.zp[82]);z=!nv;nv;});
if(z)goto Lc27d;
y=(u8)(y+1);
y=(u8)(y+1);
y=(u8)(y+1);
y=(u8)(y+1);
Lc27d:; /* rts imp */
Return();goto dispatch;
Lc286:; /* ldx zp */
x=(u8)(qbert.zp[82]);
value=({u8 nv=(qbert.zp[(u8)(121+x)]-1);z=!nv;nv;});qbert.zp[(u8)(121+x)]=value;
if(!z)goto Lc21e;
if(z)goto Lc239;
Lc28e:; /* jsr abs */
Push(194);Push(144);goto Lc29d;
Lc291:; /* ldy zp */
y=(u8)(qbert.zp[82]);
Push(194);Push(149);goto Lc4ff;
Lc296:; /* bcc rel */
if(!c)goto Lc29c;
x=(u8)(qbert.zp[82]);
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
Lc29c:; /* rts imp */
Return();goto dispatch;
Lc29d:; /* jsr abs */
Push(194);Push(159);goto Lc272;
Lc2a0:; /* lda aby */
a=(u8)(NesRead((u16)(49831+y)));
qbert.ram[16+x]=a;
Return();goto dispatch;
Lc2af:; /* jsr abs */
Push(194);Push(177);goto Lc268;
Lc2b2:; /* jsr abs */
Push(194);Push(180);goto Lc33e;
Lc2b5:; /* ldy zp */
y=(u8)(qbert.zp[82]);
x=(u8)(qbert.zp[(u8)(107+y)]);
Push(194);Push(187);goto Lc2f7;
Lc2bc:; /* beq rel */
if(z)goto Lc2f0;
x=(u8)(qbert.zp[82]);
qbert.zp[(u8)(97+x)]=y;
a=(u8)(0);
qbert.zp[(u8)(83+x)]=a;
Lc2c6:; /* jsr abs */
Push(194);Push(200);goto Lc23c;
Lc2c9:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(97+x)]);
y=(u8)(a);
a=(u8)(qbert.ram[768+y]);
a=({u8 nv=(a&3);z=!nv;nv;});
if(z)goto Lc2e9;
qbert.zp[1]=a;
a=(u8)(qbert.zp[52]);
value=3;c=a>=value;
if(!c)goto Lc2e9;
a=(u8)(0);
qbert.zp[2]=a;
c=1;
a=(u8)(4);
value=qbert.zp[1]^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
qbert.zp[1]=a;
Push(194);Push(232);goto L8290;
Lc2e9:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(qbert.zp[(u8)(97+x)]);
goto Lbf66;
Lc2f0:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(5);
qbert.zp[(u8)(83+x)]=a;
Return();goto dispatch;
Lc2f7:; /* lda aby */
a=(u8)(NesRead((u16)(97+y)));
qbert.zp[0]=a;
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc310;
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc313;
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc316;
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc30d;
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc319;
if(!z)goto Lc321;
Lc30d:; /* jmp abs */
goto Lbdf5;
Lc310:; /* jmp abs */
goto Lbdd9;
Lc313:; /* jmp abs */
goto Lbdcb;
Lc316:; /* jmp abs */
goto Lbde7;
Lc319:; /* sec imp */
c=1;
value=8^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[0]=a;
goto Lbde7;
Lc321:; /* sec imp */
c=1;
value=7^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[0]=a;
goto Lbdf5;
Lc33e:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=3;c=a>=value;
if(!c)goto Lc349;
a=(u8)(13);
goto Lc34b;
Lc349:; /* lda imm */
a=(u8)(12);
Lc34b:; /* jmp abs */
goto Lcbc3;
Lc356:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(qbert.zp[(u8)(97+x)]);
a=(u8)(a&48);
value=48;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lc363;
Push(195);Push(98);goto Lc451;
Lc363:; /* lda imm */
a=(u8)(175);
qbert.ram[160+x]=a;
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
a=({u8 nv=(qbert.zp[144]);z=!nv;nv;});
if(!z)goto Lc37c;
a=(u8)(0);
Push(195);Push(114);goto Lcbc3;
Lc373:; /* lda zp */
a=({u8 nv=(qbert.zp[144]);z=!nv;nv;});
if(!z)goto Lc37c;
a=(u8)(19);
goto Lcbc3;
Lc37c:; /* rts imp */
Return();goto dispatch;
Lc37d:; /* ldx zp */
x=(u8)(qbert.zp[82]);
y=(u8)(qbert.zp[(u8)(107+x)]);
y=({u8 nv=(y-1);z=!nv;nv;});
if(z)goto Lc38a;
y=({u8 nv=(y-1);z=!nv;nv;});
if(z)goto Lc397;
y=({u8 nv=(y-1);z=!nv;nv;});
if(z)goto Lc397;
Lc38a:; /* lda abx */
a=(u8)(qbert.ram[128+x]);
value=248;c=a>=value;
if(c)goto Lc3a1;
value=(u8)(qbert.ram[128+x]+1);qbert.ram[128+x]=value;
goto Lc3a1;
Lc397:; /* lda abx */
a=(u8)(qbert.ram[128+x]);
value=8;c=a>=value;
if(!c)goto Lc3a1;
value=(u8)(qbert.ram[128+x]-1);qbert.ram[128+x]=value;
Lc3a1:; /* ldy abx */
y=(u8)(qbert.ram[160+x]);
c=0;
a=(u8)(qbert.ram[96+x]);
value=NesRead((u16)(51595+y));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=NZ(tmp);
if(c)goto Lc418;
value=248;c=a>=value;NZ(a-value);
if(c)goto Lc418;
qbert.ram[96+x]=a;
a=(u8)(y);
value=2;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=240;c=a>=value;
if(c)goto Lc3eb;
qbert.ram[160+x]=a;
value=208;c=a>=value;NZ(a-value);
if(!c)goto Lc3c5;
goto Lc806;
Lc3c5:; /* lda zpx */
a=(u8)(qbert.zp[(u8)(107+x)]);
value=3;c=a>=value;
if(c)goto Lc3eb;
a=(u8)(qbert.ram[160+x]);
value=187;c=a>=value;
if(!c)goto Lc3eb;
value=208;c=a>=value;
if(c)goto Lc3eb;
y=(u8)(15);
Lc3d8:; /* ldx aby */
x=(u8)(qbert.ram[80+y]);
qbert.zp[0]=x;
a=(u8)(NesRead((u16)(50185+x)));
x=(u8)(qbert.zp[82]);
value=qbert.zp[(u8)(97+x)];({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lc3ec;
Lc3e6:; /* dey imp */
y=(u8)(y-1);
value=8;({u8 nv=(y-value);z=!nv;nv;});
if(!z)goto Lc3d8;
Lc3eb:; /* rts imp */
Return();goto dispatch;
Lc3ec:; /* sty zp */
qbert.zp[132]=y;
a=(u8)(qbert.zp[(u8)(107+x)]);
value=1;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lc3fc;
a=(u8)(qbert.zp[0]);
value=8;c=a>=value;
if(c)goto Lc3e6;
if(!c)goto Lc402;
Lc3fc:; /* lda zp */
a=(u8)(qbert.zp[0]);
value=8;c=a>=value;
if(!c)goto Lc3e6;
Lc402:; /* jsr abs */
Push(196);Push(4);goto Lc448;
Lc405:; /* lda imm */
a=(u8)(12);
qbert.zp[(u8)(83+x)]=a;
Return();goto dispatch;
Lc418:; /* jsr abs */
Push(196);Push(26);goto Lc806;
Lc41b:; /* lda imm */
a=(u8)(0);
qbert.ram[554]=a;
a=(u8)(4);
qbert.zp[(u8)(97+x)]=a;
Push(196);Push(38);goto Lc448;
Lc427:; /* lda imm */
a=(u8)(11);
qbert.zp[(u8)(83+x)]=a;
goto Lc196;
Lc42e:; /* rts imp */
Return();goto dispatch;
Lc42f:; /* lda zp */
a=(u8)(qbert.zp[52]);
value=3;c=a>=value;
if(!c)goto Lc438;
Push(196);Push(55);goto L8236;
Lc438:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(0);
qbert.zp[(u8)(83+x)]=a;
Push(196);Push(64);goto Lc219;
Lc441:; /* lda imm */
a=(u8)(4);
qbert.zp[(u8)(107+x)]=a;
goto Lc268;
Lc448:; /* lda abx */
a=(u8)(qbert.ram[64+x]);
a=(u8)(a&223);
Lc44d:; /* sta abx */
qbert.ram[64+x]=a;
Return();goto dispatch;
Lc451:; /* lda abx */
a=(u8)(qbert.ram[64+x]);
a=(u8)(a|32);
goto Lc44d;
Lc459:; /* ldy imm */
y=(u8)(67);
qbert.ram[18]=y;
y=(u8)(y+1);
qbert.ram[19]=y;
y=(u8)(y+1);
qbert.ram[20]=y;
a=(u8)(qbert.ram[128+x]);
qbert.ram[130]=a;
qbert.ram[131]=a;
qbert.ram[132]=a;
a=(u8)(qbert.ram[96+x]);
qbert.ram[98]=a;
qbert.ram[99]=a;
qbert.ram[100]=a;
a=(u8)(64);
qbert.zp[(u8)(121+x)]=a;
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
a=(u8)(0);
Push(196);Push(136);goto Lcbc3;
Lc489:; /* ldy abs */
y=(u8)(qbert.ram[513]);
a=(u8)(qbert.ram[529+y]);
value=7;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lc498;
a=(u8)(18);
goto Lcbc3;
Lc498:; /* lda imm */
a=(u8)(16);
goto Lcbc3;
Lc49d:; /* jsr abs */
Push(196);Push(159);goto Lc806;
Lc4a0:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(0);
qbert.zp[134]=a;
qbert.ram[16+x]=a;
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
a=(u8)(32);
qbert.zp[(u8)(121+x)]=a;
Return();goto dispatch;
Lc4c4:; /* ldy imm */
y=(u8)(0);
qbert.zp[(u8)(107+x)]=y;
a=(u8)(qbert.zp[(u8)(50+x)]);
a=({u8 nv=(a&15);z=!nv;nv;});
if(z)goto Lc4d8;
Lc4ce:; /* iny imp */
y=(u8)(y+1);
value=NesRead((u16)(50398+y));({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lc4d9;
value=4;({u8 nv=(y-value);z=!nv;nv;});
if(!z)goto Lc4ce;
Lc4d8:; /* rts imp */
Return();goto dispatch;
Lc4d9:; /* sty zpx */
qbert.zp[(u8)(107+x)]=y;
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
Return();goto dispatch;
Lc4e3:; /* pha imp */
Push(a);
a=(u8)(a&15);
y=(u8)(a);
a=(u8)(NesRead((u16)(51322+y)));
qbert.ram[128+x]=a;
qbert.ram[144+x]=a;
a=NZ(Pull());
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
y=(u8)(a);
a=(u8)(NesRead((u16)(51337+y)));
qbert.ram[96+x]=a;
qbert.ram[112+x]=a;
Return();goto dispatch;
Lc4ff:; /* txa imp */
a=(u8)(x);
Push(a);
x=(u8)(qbert.zp[(u8)(107+y)]);
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc530;
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc524;
x=({u8 nv=(x-1);z=!nv;nv;});
if(z)goto Lc518;
x=(u8)(qbert.ram[160+y]);
Push(197);Push(17);goto Lc54a;
Lc512:; /* jsr abs */
Push(197);Push(20);goto Lc55f;
Lc515:; /* jmp abs */
goto Lc539;
Lc518:; /* ldx aby */
x=(u8)(qbert.ram[160+y]);
Push(197);Push(29);goto Lc555;
Lc51e:; /* jsr abs */
Push(197);Push(32);goto Lc55f;
Lc521:; /* jmp abs */
goto Lc539;
Lc524:; /* ldx aby */
x=(u8)(qbert.ram[160+y]);
Push(197);Push(41);goto Lc555;
Lc52a:; /* jsr abs */
Push(197);Push(44);goto Lc56a;
Lc52d:; /* jmp abs */
goto Lc539;
Lc530:; /* ldx aby */
x=(u8)(qbert.ram[160+y]);
Push(197);Push(53);goto Lc54a;
Lc536:; /* jsr abs */
Push(197);Push(56);goto Lc56a;
Lc539:; /* pla imp */
a=NZ(Pull());
x=(u8)(a);
c=0;
a=(u8)(qbert.ram[160+y]);
value=NesRead((u16)(87+y));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lc549;
qbert.ram[160+y]=a;
value=240;c=a>=value;
Lc549:; /* rts imp */
Return();goto dispatch;
Lc54a:; /* clc imp */
c=0;
a=(u8)(qbert.ram[144+y]);
value=NesRead((u16)(51345+x));tmp=(u16)a+value+c;a=(u8)(tmp);
Lc551:; /* sta aby */
qbert.ram[128+y]=a;
Return();goto dispatch;
Lc555:; /* sec imp */
c=1;
a=(u8)(qbert.ram[144+y]);
value=NesRead((u16)(51345+x))^255;tmp=(u16)a+value+c;a=(u8)(tmp);
goto Lc551;
Lc55f:; /* clc imp */
c=0;
a=(u8)(qbert.ram[112+y]);
value=NesRead((u16)(51595+x));tmp=(u16)a+value+c;a=(u8)(tmp);
Lc566:; /* sta aby */
qbert.ram[96+y]=a;
Return();goto dispatch;
Lc56a:; /* stx zp */
qbert.zp[7]=x;
c=1;
a=(u8)(249);
value=qbert.zp[7]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
x=(u8)(a);
c=1;
a=(u8)(24);
value=NesRead((u16)(51595+x))^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.zp[7]=a;
c=1;
a=(u8)(qbert.ram[112+y]);
value=qbert.zp[7]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
goto Lc566;
Lc583:; /* jsr abs */
Push(197);Push(133);goto Lc75e;
Lc586:; /* lda imm */
a=(u8)(0);
qbert.ram[160+x]=a;
Push(197);Push(141);goto Lc5d3;
Lc58e:; /* ldx zp */
x=(u8)(qbert.zp[132]);
Push(197);Push(146);goto Lc5d3;
Lc593:; /* lda imm */
a=(u8)(2);
qbert.zp[134]=a;
a=(u8)(0);
Push(197);Push(155);goto Lcbc3;
Lc59c:; /* lda imm */
a=(u8)(21);
Push(197);Push(160);goto Lcbc3;
Lc5a1:; /* ldx zp */
x=(u8)(qbert.zp[82]);
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
Push(197);Push(167);goto Lc23c;
Lc5a8:; /* lda zp */
a=(u8)(qbert.zp[82]);
x=(u8)(a);
value=a;value=(u8)(value<<1);a=value;
value=a;value=(u8)(value<<1);a=value;
y=(u8)(a);
a=(u8)(qbert.ram[128+x]);
value=128;c=a>=value;
if(!c)goto Lc5c5;
a=(u8)(qbert.ram[240+y]);
c=1;
value=16^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(c)goto Lc5bf;
a=(u8)(1);
Lc5bf:; /* sta aby */
qbert.ram[240+y]=a;
goto Lc5d2;
Lc5c5:; /* lda aby */
a=(u8)(qbert.ram[240+y]);
c=0;
value=18;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(!c)goto Lc5cf;
a=(u8)(254);
Lc5cf:; /* sta aby */
qbert.ram[240+y]=a;
Lc5d2:; /* rts imp */
Return();goto dispatch;
Lc5d3:; /* lda abx */
a=(u8)(qbert.ram[128+x]);
qbert.ram[224+x]=a;
a=(u8)(qbert.ram[96+x]);
qbert.ram[176+x]=a;
Return();goto dispatch;
Lc5e0:; /* sec imp */
c=1;
a=(u8)(qbert.ram[176+x]);
value=qbert.zp[0]^255;tmp=(u16)a+value+c;a=(u8)(tmp);
qbert.ram[176+x]=a;
qbert.ram[96+x]=a;
c=0;
a=(u8)(qbert.ram[160+x]);
value=qbert.zp[0];tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=169;c=a>=value;
if(!c)goto Lc5f8;
a=(u8)(169);
Lc5f8:; /* sta abx */
qbert.ram[160+x]=a;
Return();goto dispatch;
Lc5fc:; /* jsr abs */
Push(197);Push(254);goto Lc75e;
Lc5ff:; /* lda zp */
a=(u8)(qbert.zp[27]);
a=({u8 nv=(a&1);z=!nv;nv;});
if(!z)goto Lc64f;
y=(u8)(qbert.zp[132]);
x=(u8)(qbert.ram[80+y]);
a=(u8)(NesRead((u16)(50853+x)));
qbert.zp[0]=a;
x=(u8)(qbert.zp[82]);
Push(198);Push(19);goto Lc5e0;
Lc614:; /* ldx zp */
x=(u8)(qbert.zp[132]);
Push(198);Push(24);goto Lc5e0;
Lc619:; /* ldx zp */
x=(u8)(qbert.zp[82]);
a=(u8)(qbert.ram[128+x]);
value=128;c=a>=value;({u8 nv=(a-value);z=!nv;nv;});
if(z)goto Lc650;
if(!c)goto Lc637;
y=(u8)(qbert.zp[82]);
x=(u8)(qbert.ram[160+y]);
c=1;
a=(u8)(qbert.ram[224+y]);
value=NesRead((u16)(50868+x))^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=128;c=a>=value;
if(!c)goto Lc650;
goto Lc647;
Lc637:; /* ldy zp */
y=(u8)(qbert.zp[82]);
x=(u8)(qbert.ram[160+y]);
c=0;
a=(u8)(qbert.ram[224+y]);
value=NesRead((u16)(50868+x));tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
value=127;c=a>=value;
if(c)goto Lc650;
Lc647:; /* sta aby */
qbert.ram[128+y]=a;
y=(u8)(qbert.zp[132]);
qbert.ram[128+y]=a;
Lc64f:; /* rts imp */
Return();goto dispatch;
Lc650:; /* ldy zp */
y=(u8)(qbert.zp[82]);
a=(u8)(128);
Push(198);Push(86);goto Lc647;
Lc657:; /* ldx zp */
x=(u8)(qbert.zp[132]);
a=(u8)(0);
qbert.ram[80+x]=a;
a=(u8)(32);
qbert.ram[160+x]=a;
x=(u8)(qbert.zp[82]);
qbert.ram[160+x]=a;
value=(u8)(qbert.zp[(u8)(83+x)]+1);qbert.zp[(u8)(83+x)]=value;
Return();goto dispatch;
Lc66b:; /* jsr abs */
Push(198);Push(109);goto Lc75e;
Lc66e:; /* lda abx */
a=({u8 nv=(qbert.ram[160+x]);z=!nv;nv;});
if(z)goto Lc67e;
value=({u8 nv=(qbert.ram[160+x]-1);z=!nv;nv;});qbert.ram[160+x]=value;
if(!z)goto Lc67d;
a=(u8)(23);
Push(198);Push(124);goto Lcbc3;
Lc67d:; /* rts imp */
Return();goto dispatch;
Lc67e:; /* jsr abs */
Push(198);Push(128);goto Lc75e;
Lc681:; /* ldy zp */
y=(u8)(qbert.zp[132]);
a=(u8)(0);
qbert.ram[16+y]=a;
value=(u8)(qbert.ram[96+x]+1);qbert.ram[96+x]=value;
a=(u8)(qbert.ram[96+x]);
value=52;c=a>=value;
if(c)goto Lc693;
Return();goto dispatch;
Lc693:; /* lda imm */
a=(u8)(4);
qbert.zp[(u8)(97+x)]=a;
Push(198);Push(153);goto Lc2c6;
Lc69a:; /* lda imm */
a=(u8)(0);
qbert.zp[135]=a;
qbert.zp[134]=a;
qbert.ram[554]=a;
goto Lc42f;
Lc75e:; /* pha imp */
Push(a);
a=(u8)(x);
Push(a);
x=(u8)(qbert.zp[73]);
c=0;
a=({u8 nv=(qbert.ram[554]);z=!nv;nv;});
if(z)goto Lc776;
value=11;tmp=(u16)a+value+c;a=(u8)(tmp);
c=1;
value=NesRead((u16)(47122+x))^255;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);c=tmp>255;a=(u8)(tmp);
if(!c)goto Lc776;
a=(u8)(0);
qbert.ram[554]=a;
Lc776:; /* pla imp */
a=NZ(Pull());
x=(u8)(a);
a=NZ(Pull());
Return();goto dispatch;
Lc77a:; /* ldy imm */
y=(u8)(9);
a=(u8)(0);
Lc77e:; /* sta abx */
qbert.ram[80+x]=a;
x=(u8)(x+1);
value=15;({u8 nv=(x-value);z=!nv;nv;});
if(!z)goto Lc77e;
a=(u8)(qbert.zp[73]);
value=a;value=(u8)(value<<1);a=value;
y=(u8)(a);
a=(u8)(NesRead((u16)(51250+y)));
qbert.zp[0]=a;
a=(u8)(NesRead((u16)(51251+y)));
qbert.zp[1]=a;
x=(u8)(16);
y=(u8)(1);
Lc798:; /* lsr zp */
value=qbert.zp[1];c=value&1;value=(u8)(value>>1);qbert.zp[1]=value;
value=qbert.zp[0];tmp=c;c=value&1;value=(u8)((value>>1)|((u8)tmp<<7));qbert.zp[0]=value;
if(!c)goto Lc7a3;
x=(u8)(x-1);
a=(u8)(y);
qbert.ram[80+x]=a;
Lc7a3:; /* iny imp */
y=(u8)(y+1);
value=16;({u8 nv=(y-value);z=!nv;nv;});
if(!z)goto Lc798;
x=(u8)(qbert.zp[73]);
y=(u8)(15);
Lc7ac:; /* ldx aby */
x=({u8 nv=(qbert.ram[80+y]);z=!nv;nv;});
if(z)goto Lc7c2;
a=(u8)(64);
qbert.ram[16+y]=a;
a=(u8)(NesRead((u16)(51221+x)));
qbert.ram[128+y]=a;
a=(u8)(NesRead((u16)(51235+x)));
qbert.ram[96+y]=a;
Lc7c2:; /* dey imp */
y=(u8)(y-1);
value=8;({u8 nv=(y-value);z=!nv;nv;});
if(!z)goto Lc7ac;
Return();goto dispatch;
Lc7c8:; /* lda zp */
a=(u8)(qbert.zp[27]);
a=({u8 nv=(a&3);z=!nv;nv;});
if(!z)goto Lc805;
x=(u8)(15);
Lc7d0:; /* lda abx */
a=({u8 nv=(qbert.ram[80+x]);z=!nv;nv;});
if(z)goto Lc7e3;
y=(u8)(qbert.ram[16+x]);
y=(u8)(y+1);
value=67;c=y>=value;
if(!c)goto Lc7df;
y=(u8)(63);
Lc7df:; /* tya imp */
a=(u8)(y);
qbert.ram[16+x]=a;
Lc7e3:; /* dex imp */
x=(u8)(x-1);
value=8;({u8 nv=(x-value);z=!nv;nv;});
if(!z)goto Lc7d0;
a=(u8)(qbert.zp[27]);
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
value=a;value=(u8)(value>>1);a=value;
a=(u8)(a&3);
value=3;({u8 nv=(a-value);z=!nv;nv;});
if(!z)goto Lc7f5;
a=(u8)(0);
Lc7f5:; /* sta zp */
qbert.zp[7]=a;
c=0;
value=52;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Push(199);Push(252);goto L84a1;
Lc7fd:; /* clc imp */
c=0;
a=(u8)(qbert.zp[7]);
value=55;tmp=(u16)a+value+c;v=!!((a^tmp)&(value^tmp)&128);a=(u8)(tmp);
Push(200);Push(4);goto L84a1;
Lc805:; /* rts imp */
Return();goto dispatch;
Lc806:; /* php imp */
Push(c|(z<<1)|(p&12)|48|(v<<6)|(n<<7));
Push(a);
a=(u8)(x);
Push(a);
a=(u8)(y);
Push(a);
Push(200);Push(14);goto Lb149;
Lc80f:; /* pla imp */
a=NZ(Pull());
y=(u8)(a);
a=NZ(Pull());
x=(u8)(a);
a=NZ(Pull());
value=Pull();c=value&1;z=!!(value&2);p=value&12;v=!!(value&64);n=value>>7;
Return();goto dispatch;
L8236:;
Return();goto dispatch;
L8265:;
Return();goto dispatch;
L832d:;
Return();goto dispatch;
L83e0:;
Return();goto dispatch;
L83e4:;
Return();goto dispatch;
L84a1:;
Return();goto dispatch;
Lbc24:;
NesBuildBoard();
Return();goto dispatch;
Lbe1c:;
NesPaintBoard();
Return();goto dispatch;
Lbfad:;
Return();goto dispatch;
Lbfcb:;
Return();goto dispatch;
Lcb5d:;
Return();goto dispatch;
Lcb89:;
Return();goto dispatch;
Lcbc3:;
NesSoundRequest(a);a=NZ(qbert.zp[0x1c]&127);
Return();goto dispatch;
Le4c6:;
Return();goto dispatch;
dispatch: if(qbert.fault)goto done;switch(pc){case 65535:goto done;
case 33100:goto L814c;
case 33104:goto L8150;
case 33334:goto L8236;
case 33381:goto L8265;
case 33424:goto L8290;
case 33433:goto L8299;
case 33441:goto L82a1;
case 33467:goto L82bb;
case 33472:goto L82c0;
case 33495:goto L82d7;
case 33516:goto L82ec;
case 33518:goto L82ee;
case 33527:goto L82f7;
case 33532:goto L82fc;
case 33535:goto L82ff;
case 33539:goto L8303;
case 33561:goto L8319;
case 33577:goto L8329;
case 33580:goto L832c;
case 33581:goto L832d;
case 33760:goto L83e0;
case 33764:goto L83e4;
case 33953:goto L84a1;
case 40051:goto L9c73;
case 40064:goto L9c80;
case 40069:goto L9c85;
case 40556:goto L9e6c;
case 40674:goto L9ee2;
case 40681:goto L9ee9;
case 40689:goto L9ef1;
case 40692:goto L9ef4;
case 40695:goto L9ef7;
case 40712:goto L9f08;
case 40741:goto L9f25;
case 40744:goto L9f28;
case 40747:goto L9f2b;
case 40750:goto L9f2e;
case 40753:goto L9f31;
case 40756:goto L9f34;
case 40765:goto L9f3d;
case 40768:goto L9f40;
case 40779:goto L9f4b;
case 40794:goto L9f5a;
case 40799:goto L9f5f;
case 40816:goto L9f70;
case 40833:goto L9f81;
case 40851:goto L9f93;
case 40862:goto L9f9e;
case 40870:goto L9fa6;
case 40887:goto L9fb7;
case 40892:goto L9fbc;
case 40922:goto L9fda;
case 41031:goto La047;
case 41038:goto La04e;
case 41055:goto La05f;
case 41067:goto La06b;
case 41078:goto La076;
case 41079:goto La077;
case 41116:goto La09c;
case 41127:goto La0a7;
case 41130:goto La0aa;
case 41133:goto La0ad;
case 41138:goto La0b2;
case 41139:goto La0b3;
case 41167:goto La0cf;
case 41173:goto La0d5;
case 41178:goto La0da;
case 41181:goto La0dd;
case 41185:goto La0e1;
case 41201:goto La0f1;
case 41380:goto La1a4;
case 41408:goto La1c0;
case 41416:goto La1c8;
case 42949:goto La7c5;
case 42966:goto La7d6;
case 42974:goto La7de;
case 42994:goto La7f2;
case 43007:goto La7ff;
case 43034:goto La81a;
case 43041:goto La821;
case 43044:goto La824;
case 43070:goto La83e;
case 43080:goto La848;
case 43088:goto La850;
case 43103:goto La85f;
case 43110:goto La866;
case 43121:goto La871;
case 43136:goto La880;
case 43163:goto La89b;
case 43191:goto La8b7;
case 43196:goto La8bc;
case 43201:goto La8c1;
case 43215:goto La8cf;
case 43236:goto La8e4;
case 43259:goto La8fb;
case 43273:goto La909;
case 43283:goto La913;
case 43309:goto La92d;
case 43317:goto La935;
case 43325:goto La93d;
case 43333:goto La945;
case 43348:goto La954;
case 43375:goto La96f;
case 43376:goto La970;
case 43379:goto La973;
case 43387:goto La97b;
case 43395:goto La983;
case 43420:goto La99c;
case 43433:goto La9a9;
case 43446:goto La9b6;
case 43463:goto La9c7;
case 43482:goto La9da;
case 43507:goto La9f3;
case 43508:goto La9f4;
case 43511:goto La9f7;
case 43519:goto La9ff;
case 43529:goto Laa09;
case 43532:goto Laa0c;
case 43548:goto Laa1c;
case 43554:goto Laa22;
case 43557:goto Laa25;
case 43565:goto Laa2d;
case 43575:goto Laa37;
case 43578:goto Laa3a;
case 43594:goto Laa4a;
case 43600:goto Laa50;
case 43626:goto Laa6a;
case 43640:goto Laa78;
case 43667:goto Laa93;
case 43698:goto Laab2;
case 43704:goto Laab8;
case 43713:goto Laac1;
case 43732:goto Laad4;
case 43749:goto Laae5;
case 43757:goto Laaed;
case 45347:goto Lb123;
case 45361:goto Lb131;
case 45371:goto Lb13b;
case 45385:goto Lb149;
case 45390:goto Lb14e;
case 45393:goto Lb151;
case 45403:goto Lb15b;
case 45432:goto Lb178;
case 45437:goto Lb17d;
case 45438:goto Lb17e;
case 45449:goto Lb189;
case 45491:goto Lb1b3;
case 45507:goto Lb1c3;
case 45523:goto Lb1d3;
case 45539:goto Lb1e3;
case 45555:goto Lb1f3;
case 45571:goto Lb203;
case 45587:goto Lb213;
case 45603:goto Lb223;
case 45619:goto Lb233;
case 45635:goto Lb243;
case 45648:goto Lb250;
case 45653:goto Lb255;
case 45660:goto Lb25c;
case 45665:goto Lb261;
case 45671:goto Lb267;
case 45676:goto Lb26c;
case 45682:goto Lb272;
case 45687:goto Lb277;
case 45693:goto Lb27d;
case 45698:goto Lb282;
case 45703:goto Lb287;
case 45709:goto Lb28d;
case 45714:goto Lb292;
case 45719:goto Lb297;
case 45725:goto Lb29d;
case 45730:goto Lb2a2;
case 45736:goto Lb2a8;
case 45741:goto Lb2ad;
case 45747:goto Lb2b3;
case 45753:goto Lb2b9;
case 45784:goto Lb2d8;
case 45790:goto Lb2de;
case 45815:goto Lb2f7;
case 45840:goto Lb310;
case 45854:goto Lb31e;
case 45876:goto Lb334;
case 45902:goto Lb34e;
case 45905:goto Lb351;
case 45906:goto Lb352;
case 45919:goto Lb35f;
case 45930:goto Lb36a;
case 45935:goto Lb36f;
case 45946:goto Lb37a;
case 45951:goto Lb37f;
case 45982:goto Lb39e;
case 46000:goto Lb3b0;
case 46021:goto Lb3c5;
case 46026:goto Lb3ca;
case 46032:goto Lb3d0;
case 46059:goto Lb3eb;
case 46064:goto Lb3f0;
case 46076:goto Lb3fc;
case 46081:goto Lb401;
case 46084:goto Lb404;
case 46116:goto Lb424;
case 46121:goto Lb429;
case 46135:goto Lb437;
case 46140:goto Lb43c;
case 46150:goto Lb446;
case 46167:goto Lb457;
case 46185:goto Lb469;
case 46190:goto Lb46e;
case 46202:goto Lb47a;
case 46207:goto Lb47f;
case 46210:goto Lb482;
case 46230:goto Lb496;
case 46233:goto Lb499;
case 46259:goto Lb4b3;
case 46263:goto Lb4b7;
case 46264:goto Lb4b8;
case 46290:goto Lb4d2;
case 46294:goto Lb4d6;
case 46295:goto Lb4d7;
case 46308:goto Lb4e4;
case 46311:goto Lb4e7;
case 46323:goto Lb4f3;
case 46326:goto Lb4f6;
case 46335:goto Lb4ff;
case 46354:goto Lb512;
case 46365:goto Lb51d;
case 46366:goto Lb51e;
case 46374:goto Lb526;
case 46387:goto Lb533;
case 46390:goto Lb536;
case 46401:goto Lb541;
case 46408:goto Lb548;
case 46419:goto Lb553;
case 46423:goto Lb557;
case 46465:goto Lb581;
case 46489:goto Lb599;
case 46502:goto Lb5a6;
case 46512:goto Lb5b0;
case 46513:goto Lb5b1;
case 46524:goto Lb5bc;
case 46562:goto Lb5e2;
case 46586:goto Lb5fa;
case 46599:goto Lb607;
case 46609:goto Lb611;
case 46610:goto Lb612;
case 46621:goto Lb61d;
case 46629:goto Lb625;
case 46648:goto Lb638;
case 46650:goto Lb63a;
case 46652:goto Lb63c;
case 46662:goto Lb646;
case 46684:goto Lb65c;
case 46686:goto Lb65e;
case 46693:goto Lb665;
case 46704:goto Lb670;
case 46714:goto Lb67a;
case 46739:goto Lb693;
case 46749:goto Lb69d;
case 46772:goto Lb6b4;
case 46784:goto Lb6c0;
case 46813:goto Lb6dd;
case 46832:goto Lb6f0;
case 46838:goto Lb6f6;
case 46849:goto Lb701;
case 46894:goto Lb72e;
case 46901:goto Lb735;
case 46909:goto Lb73d;
case 47555:goto Lb9c3;
case 47577:goto Lb9d9;
case 47592:goto Lb9e8;
case 47612:goto Lb9fc;
case 47616:goto Lba00;
case 47624:goto Lba08;
case 47625:goto Lba09;
case 47643:goto Lba1b;
case 47650:goto Lba22;
case 47655:goto Lba27;
case 47658:goto Lba2a;
case 47671:goto Lba37;
case 47676:goto Lba3c;
case 47698:goto Lba52;
case 47705:goto Lba59;
case 47725:goto Lba6d;
case 47746:goto Lba82;
case 47750:goto Lba86;
case 47754:goto Lba8a;
case 47758:goto Lba8e;
case 47778:goto Lbaa2;
case 47799:goto Lbab7;
case 47807:goto Lbabf;
case 47811:goto Lbac3;
case 47820:goto Lbacc;
case 47827:goto Lbad3;
case 47834:goto Lbada;
case 47861:goto Lbaf5;
case 47889:goto Lbb11;
case 47896:goto Lbb18;
case 47900:goto Lbb1c;
case 47927:goto Lbb37;
case 47955:goto Lbb53;
case 47962:goto Lbb5a;
case 47966:goto Lbb5e;
case 47993:goto Lbb79;
case 48021:goto Lbb95;
case 48028:goto Lbb9c;
case 48032:goto Lbba0;
case 48059:goto Lbbbb;
case 48087:goto Lbbd7;
case 48094:goto Lbbde;
case 48164:goto Lbc24;
case 48587:goto Lbdcb;
case 48597:goto Lbdd5;
case 48601:goto Lbdd9;
case 48611:goto Lbde3;
case 48615:goto Lbde7;
case 48625:goto Lbdf1;
case 48629:goto Lbdf5;
case 48639:goto Lbdff;
case 48641:goto Lbe01;
case 48645:goto Lbe05;
case 48665:goto Lbe19;
case 48668:goto Lbe1c;
case 48891:goto Lbefb;
case 48936:goto Lbf28;
case 48938:goto Lbf2a;
case 48943:goto Lbf2f;
case 48947:goto Lbf33;
case 48952:goto Lbf38;
case 48963:goto Lbf43;
case 48964:goto Lbf44;
case 48991:goto Lbf5f;
case 48993:goto Lbf61;
case 48998:goto Lbf66;
case 49023:goto Lbf7f;
case 49026:goto Lbf82;
case 49040:goto Lbf90;
case 49051:goto Lbf9b;
case 49066:goto Lbfaa;
case 49069:goto Lbfad;
case 49099:goto Lbfcb;
case 49454:goto Lc12e;
case 49460:goto Lc134;
case 49471:goto Lc13f;
case 49477:goto Lc145;
case 49489:goto Lc151;
case 49538:goto Lc182;
case 49541:goto Lc185;
case 49548:goto Lc18c;
case 49552:goto Lc190;
case 49555:goto Lc193;
case 49558:goto Lc196;
case 49649:goto Lc1f1;
case 49686:goto Lc216;
case 49689:goto Lc219;
case 49694:goto Lc21e;
case 49695:goto Lc21f;
case 49698:goto Lc222;
case 49712:goto Lc230;
case 49721:goto Lc239;
case 49724:goto Lc23c;
case 49731:goto Lc243;
case 49768:goto Lc268;
case 49771:goto Lc26b;
case 49778:goto Lc272;
case 49789:goto Lc27d;
case 49798:goto Lc286;
case 49806:goto Lc28e;
case 49809:goto Lc291;
case 49814:goto Lc296;
case 49820:goto Lc29c;
case 49821:goto Lc29d;
case 49824:goto Lc2a0;
case 49839:goto Lc2af;
case 49842:goto Lc2b2;
case 49845:goto Lc2b5;
case 49852:goto Lc2bc;
case 49862:goto Lc2c6;
case 49865:goto Lc2c9;
case 49897:goto Lc2e9;
case 49904:goto Lc2f0;
case 49911:goto Lc2f7;
case 49933:goto Lc30d;
case 49936:goto Lc310;
case 49939:goto Lc313;
case 49942:goto Lc316;
case 49945:goto Lc319;
case 49953:goto Lc321;
case 49982:goto Lc33e;
case 49993:goto Lc349;
case 49995:goto Lc34b;
case 50006:goto Lc356;
case 50019:goto Lc363;
case 50035:goto Lc373;
case 50044:goto Lc37c;
case 50045:goto Lc37d;
case 50058:goto Lc38a;
case 50071:goto Lc397;
case 50081:goto Lc3a1;
case 50117:goto Lc3c5;
case 50136:goto Lc3d8;
case 50150:goto Lc3e6;
case 50155:goto Lc3eb;
case 50156:goto Lc3ec;
case 50172:goto Lc3fc;
case 50178:goto Lc402;
case 50181:goto Lc405;
case 50200:goto Lc418;
case 50203:goto Lc41b;
case 50215:goto Lc427;
case 50222:goto Lc42e;
case 50223:goto Lc42f;
case 50232:goto Lc438;
case 50241:goto Lc441;
case 50248:goto Lc448;
case 50253:goto Lc44d;
case 50257:goto Lc451;
case 50265:goto Lc459;
case 50313:goto Lc489;
case 50328:goto Lc498;
case 50333:goto Lc49d;
case 50336:goto Lc4a0;
case 50372:goto Lc4c4;
case 50382:goto Lc4ce;
case 50392:goto Lc4d8;
case 50393:goto Lc4d9;
case 50403:goto Lc4e3;
case 50431:goto Lc4ff;
case 50450:goto Lc512;
case 50453:goto Lc515;
case 50456:goto Lc518;
case 50462:goto Lc51e;
case 50465:goto Lc521;
case 50468:goto Lc524;
case 50474:goto Lc52a;
case 50477:goto Lc52d;
case 50480:goto Lc530;
case 50486:goto Lc536;
case 50489:goto Lc539;
case 50505:goto Lc549;
case 50506:goto Lc54a;
case 50513:goto Lc551;
case 50517:goto Lc555;
case 50527:goto Lc55f;
case 50534:goto Lc566;
case 50538:goto Lc56a;
case 50563:goto Lc583;
case 50566:goto Lc586;
case 50574:goto Lc58e;
case 50579:goto Lc593;
case 50588:goto Lc59c;
case 50593:goto Lc5a1;
case 50600:goto Lc5a8;
case 50623:goto Lc5bf;
case 50629:goto Lc5c5;
case 50639:goto Lc5cf;
case 50642:goto Lc5d2;
case 50643:goto Lc5d3;
case 50656:goto Lc5e0;
case 50680:goto Lc5f8;
case 50684:goto Lc5fc;
case 50687:goto Lc5ff;
case 50708:goto Lc614;
case 50713:goto Lc619;
case 50743:goto Lc637;
case 50759:goto Lc647;
case 50767:goto Lc64f;
case 50768:goto Lc650;
case 50775:goto Lc657;
case 50795:goto Lc66b;
case 50798:goto Lc66e;
case 50813:goto Lc67d;
case 50814:goto Lc67e;
case 50817:goto Lc681;
case 50835:goto Lc693;
case 50842:goto Lc69a;
case 51038:goto Lc75e;
case 51062:goto Lc776;
case 51066:goto Lc77a;
case 51070:goto Lc77e;
case 51096:goto Lc798;
case 51107:goto Lc7a3;
case 51116:goto Lc7ac;
case 51138:goto Lc7c2;
case 51144:goto Lc7c8;
case 51152:goto Lc7d0;
case 51167:goto Lc7df;
case 51171:goto Lc7e3;
case 51189:goto Lc7f5;
case 51197:goto Lc7fd;
case 51205:goto Lc805;
case 51206:goto Lc806;
case 51215:goto Lc80f;
case 52061:goto Lcb5d;
case 52105:goto Lcb89;
case 52163:goto Lcbc3;
case 58566:goto Le4c6;
default:goto fault;}
fault:qbert.fault=4;nes_fault_pc=pc;
done:;
