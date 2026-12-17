jit_00b1:{ /* INC zpg */
current_cycle+=5u;
u8 jit_value=(u8)(zp_ram[0xb8u]+1u);N_FLAG=Z_FLAG=jit_value;
zp_ram[0xb8u]=jit_value;
goto jit_00b3;
}
jit_00b3:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_00b7;}
goto jit_00b5;
}
jit_00b5:{ /* INC zpg */
current_cycle+=5u;
u8 jit_value=(u8)(zp_ram[0xb9u]+1u);N_FLAG=Z_FLAG=jit_value;
zp_ram[0xb9u]=jit_value;
goto jit_00b7;
}
jit_00b7:{ /* LDA abs */
current_cycle+=4u;
u16 jit_base=((u16)zp_ram[0xb8]|((u16)zp_ram[0xb9]<<8));
RA=read_byte(jit_base);N_FLAG=Z_FLAG=RA;
goto jit_00ba;
}
jit_00ba:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x3au;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_00bc;
}
jit_00bc:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;goto jit_00c8;}
goto jit_00be;
}
jit_00be:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x20u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_00c0;
}
jit_00c0:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_00b1;}
goto jit_00c2;
}
jit_00c2:{ /* SEC imp */
current_cycle+=2u;
PFLAGS|=PFLAG_C;
goto jit_00c3;
}
jit_00c3:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0x30u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_00c5;
}
jit_00c5:{ /* SEC imp */
current_cycle+=2u;
PFLAGS|=PFLAG_C;
goto jit_00c6;
}
jit_00c6:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0xd0u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_00c8;
}
jit_00c8:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_d3d6:{ /* ASL acc */
current_cycle+=2u;
u8 jit_value=RA;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1);
N_FLAG=Z_FLAG=jit_value;
RA=jit_value;
goto jit_d3d7;
}
jit_d3d7:{ /* ADC imm */
current_cycle+=2u;
cpu_do_adc_op(&RA,0x36u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_d3d9;
}
jit_d3d9:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=2u;RPC=0xd410u;continue;}
goto jit_d3db;
}
jit_d3db:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x5eu]=RA;
goto jit_d3dd;
}
jit_d3dd:{ /* TSX imp */
current_cycle+=2u;
RX=RSP;N_FLAG=Z_FLAG=RX;
goto jit_d3de;
}
jit_d3de:{ /* CPX zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x5eu];N_FLAG=Z_FLAG=(u8)(RX-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RX>=jit_value);
goto jit_d3e0;
}
jit_d3e0:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=2u;RPC=0xd410u;continue;}
goto jit_d3e2;
}
jit_d3e2:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_d624:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x9bu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_d626;
}
jit_d626:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xd647u;continue;}
goto jit_d628;
}
jit_d628:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_d629;
}
jit_d629:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_d62a;
}
jit_d62a:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x51u];N_FLAG=Z_FLAG=RA;
goto jit_d62c;
}
jit_d62c:{ /* CMP iny */
current_cycle+=5u;
u8 jit_zp=0x9bu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
u8 jit_value=read_byte(jit_address);N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_d62e;
}
jit_d62e:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;RPC=0xd648u;continue;}
goto jit_d630;
}
jit_d630:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xd635u;continue;}
goto jit_d632;
}
jit_d632:{ /* DEY imp */
current_cycle+=2u;
RY--;N_FLAG=Z_FLAG=RY;
goto jit_d633;
}
jit_d633:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;RPC=0xd63eu;continue;}
RPC=0xd635u;continue;
}
jit_d9b6:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0xb8u;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_d9b8;
}
jit_d9b8:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xd9a2u;continue;}
goto jit_d9ba;
}
jit_d9ba:{ /* CMP zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x0eu];N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_d9bc;
}
jit_d9bc:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xd9a2u;continue;}
goto jit_d9be;
}
jit_d9be:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_d9bf;
}
jit_d9bf:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x22u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_d9c1;
}
jit_d9c1:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_d9b6;}
RPC=0xd9c3u;continue;
}
jit_dd6b:{ /* BIT zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x38u];N_FLAG=jit_value;Z_FLAG=RA&jit_value;PFLAGS=(PFLAGS&~PFLAG_V)|(jit_value&PFLAG_V);
goto jit_dd6d;
}
jit_dd6d:{ /* BIT zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x11u];N_FLAG=jit_value;Z_FLAG=RA&jit_value;PFLAGS=(PFLAGS&~PFLAG_V)|(jit_value&PFLAG_V);
goto jit_dd6f;
}
jit_dd6f:{ /* BMI rel */
current_cycle+=2u;if(N_FLAG&128u){current_cycle+=1u;RPC=0xdd74u;continue;}
goto jit_dd71;
}
jit_dd71:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;RPC=0xdd76u;continue;}
goto jit_dd73;
}
jit_dd73:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_dd7b:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0xb8u];N_FLAG=Z_FLAG=RX;
goto jit_dd7d;
}
jit_dd7d:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_dd81;}
RPC=0xdd7fu;continue;
}
jit_dd81:{ /* DEC zpg */
current_cycle+=5u;
u8 jit_value=(u8)(zp_ram[0xb8u]-1u);N_FLAG=Z_FLAG=jit_value;
zp_ram[0xb8u]=jit_value;
goto jit_dd83;
}
jit_dd83:{ /* LDX imm */
current_cycle+=2u;
RX=0x00u;N_FLAG=Z_FLAG=RX;
goto jit_dd85;
}
jit_dd85:{ /* BIT zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x48u];N_FLAG=jit_value;Z_FLAG=RA&jit_value;PFLAGS=(PFLAGS&~PFLAG_V)|(jit_value&PFLAG_V);
goto jit_dd87;
}
jit_dd87:{ /* TXA imp */
current_cycle+=2u;
RA=RX;N_FLAG=Z_FLAG=RA;
goto jit_dd88;
}
jit_dd88:{ /* PHA imp */
current_cycle+=3u;
push_byte(RA);
goto jit_dd89;
}
jit_dd89:{ /* LDA imm */
current_cycle+=2u;
RA=0x01u;N_FLAG=Z_FLAG=RA;
goto jit_dd8b;
}
jit_dd8b:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xddu);push_byte(0x8du);
goto jit_d3d6;
}
jit_dd8e:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xddu);push_byte(0x90u);
goto jit_de60;
}
jit_dd91:{ /* LDA imm */
current_cycle+=2u;
RA=0x00u;N_FLAG=Z_FLAG=RA;
goto jit_dd93;
}
jit_dd93:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x89u]=RA;
goto jit_dd95;
}
jit_dd95:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xddu);push_byte(0x97u);
goto jit_00b7;
}
jit_dd98:{ /* SEC imp */
current_cycle+=2u;
PFLAGS|=PFLAG_C;
goto jit_dd99;
}
jit_dd99:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0xcfu,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_dd9b;
}
jit_dd9b:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_ddb4;}
goto jit_dd9d;
}
jit_dd9d:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x03u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_dd9f;
}
jit_dd9f:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;goto jit_ddb4;}
goto jit_dda1;
}
jit_dda1:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x01u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_dda3;
}
jit_dda3:{ /* ROL acc */
current_cycle+=2u;
u8 jit_value=RA;u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
RA=jit_value;
RPC=0xdda4u;continue;
}
jit_ddb4:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0x89u];N_FLAG=Z_FLAG=RX;
goto jit_ddb6;
}
jit_ddb6:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;RPC=0xdde4u;continue;}
goto jit_ddb8;
}
jit_ddb8:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=2u;RPC=0xde35u;continue;}
goto jit_ddba;
}
jit_ddba:{ /* ADC imm */
current_cycle+=2u;
cpu_do_adc_op(&RA,0x07u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_ddbc;
}
jit_ddbc:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=2u;RPC=0xde35u;continue;}
goto jit_ddbe;
}
jit_ddbe:{ /* ADC zpg */
current_cycle+=3u;
cpu_do_adc_op(&RA,zp_ram[0x11u],&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_ddc0;
}
jit_ddc0:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;RPC=0xddc5u;continue;}
RPC=0xddc2u;continue;
}
jit_ddd7:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xddu);push_byte(0xd9u);
RPC=0xddfdu;continue;
}
jit_ddda:{ /* PLA imp */
current_cycle+=4u;
RA=pop_byte;N_FLAG=Z_FLAG=RA;
goto jit_dddb;
}
jit_dddb:{ /* LDY zpg */
current_cycle+=3u;
RY=zp_ram[0x87u];N_FLAG=Z_FLAG=RY;
goto jit_dddd;
}
jit_dddd:{ /* BPL rel */
current_cycle+=2u;if(!(N_FLAG&128u)){current_cycle+=1u;RPC=0xddf6u;continue;}
goto jit_dddf;
}
jit_dddf:{ /* TAX imp */
current_cycle+=2u;
RX=RA;N_FLAG=Z_FLAG=RX;
RPC=0xdde0u;continue;
}
jit_de05:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdeu);push_byte(0x07u);
RPC=0xde10u;continue;
}
jit_de08:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x89u];N_FLAG=Z_FLAG=RA;
goto jit_de0a;
}
jit_de0a:{ /* JMP abs */
current_cycle+=3u;
RPC=0xdd86u;continue;
}
jit_de19:{ /* INC zpg */
current_cycle+=5u;
u8 jit_value=(u8)(zp_ram[0x5eu]+1u);N_FLAG=Z_FLAG=jit_value;
zp_ram[0x5eu]=jit_value;
goto jit_de1b;
}
jit_de1b:{ /* PLA imp */
current_cycle+=4u;
RA=pop_byte;N_FLAG=Z_FLAG=RA;
goto jit_de1c;
}
jit_de1c:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x5fu]=RA;
goto jit_de1e;
}
jit_de1e:{ /* TYA imp */
current_cycle+=2u;
RA=RY;N_FLAG=Z_FLAG=RA;
goto jit_de1f;
}
jit_de1f:{ /* PHA imp */
current_cycle+=3u;
push_byte(RA);
goto jit_de20;
}
jit_de20:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdeu);push_byte(0x22u);
goto jit_eb72;
}
jit_de23:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0xa1u];N_FLAG=Z_FLAG=RA;
goto jit_de25;
}
jit_de25:{ /* PHA imp */
current_cycle+=3u;
push_byte(RA);
goto jit_de26;
}
jit_de26:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0xa0u];N_FLAG=Z_FLAG=RA;
goto jit_de28;
}
jit_de28:{ /* PHA imp */
current_cycle+=3u;
push_byte(RA);
RPC=0xde29u;continue;
}
jit_de32:{ /* JMP ind */
current_cycle+=6u;
u16 jit_base=((u16)0x5eu|((u16)0x00u<<8));
RPC=read_byte(jit_base)|((u16)read_byte((u16)(jit_base+1u))<<8);continue;
}
jit_de37:{ /* PLA imp */
current_cycle+=4u;
RA=pop_byte;N_FLAG=Z_FLAG=RA;
goto jit_de38;
}
jit_de38:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_de5d;}
goto jit_de3a;
}
jit_de3a:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x64u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_de3c;
}
jit_de3c:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_de41;}
goto jit_de3e;
}
jit_de3e:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdeu);push_byte(0x40u);
RPC=0xdd6au;continue;
}
jit_de41:{ /* STY zpg */
current_cycle+=3u;
zp_ram[0x87u]=RY;
RPC=0xde43u;continue;
}
jit_de5d:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x9du];N_FLAG=Z_FLAG=RA;
goto jit_de5f;
}
jit_de5f:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_de60:{ /* LDA imm */
current_cycle+=2u;
RA=0x00u;N_FLAG=Z_FLAG=RA;
goto jit_de62;
}
jit_de62:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x11u]=RA;
goto jit_de64;
}
jit_de64:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdeu);push_byte(0x66u);
goto jit_00b1;
}
jit_de67:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;goto jit_de6c;}
goto jit_de69;
}
jit_de69:{ /* JMP abs */
current_cycle+=3u;
RPC=0xec4au;continue;
}
jit_de6c:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdeu);push_byte(0x6eu);
goto jit_e07d;
}
jit_de6f:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;goto jit_ded5;}
goto jit_de71;
}
jit_de71:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x2eu;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_de73;
}
jit_de73:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_de69;}
goto jit_de75;
}
jit_de75:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0xc9u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_de77;
}
jit_de77:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xdeceu;continue;}
RPC=0xde79u;continue;
}
jit_dec2:{ /* CMP iny */
current_cycle+=5u;
u8 jit_zp=0xb8u;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
u8 jit_value=read_byte(jit_address);N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_dec4;
}
jit_dec4:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;RPC=0xdec9u;continue;}
goto jit_dec6;
}
jit_dec6:{ /* JMP abs */
current_cycle+=3u;
goto jit_00b1;
}
jit_ded5:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdeu);push_byte(0xd7u);
goto jit_dfe3;
}
jit_ded8:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa0u]=RA;
goto jit_deda;
}
jit_deda:{ /* STY zpg */
current_cycle+=3u;
zp_ram[0xa1u]=RY;
goto jit_dedc;
}
jit_dedc:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0x11u];N_FLAG=Z_FLAG=RX;
goto jit_dede;
}
jit_dede:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_dee5;}
RPC=0xdee0u;continue;
}
jit_dee5:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0x12u];N_FLAG=Z_FLAG=RX;
goto jit_dee7;
}
jit_dee7:{ /* BPL rel */
current_cycle+=2u;if(!(N_FLAG&128u)){current_cycle+=1u;goto jit_def6;}
RPC=0xdee9u;continue;
}
jit_def6:{ /* JMP abs */
current_cycle+=3u;
goto jit_eaf9;
}
jit_dfe3:{ /* LDX imm */
current_cycle+=2u;
RX=0x00u;N_FLAG=Z_FLAG=RX;
goto jit_dfe5;
}
jit_dfe5:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdfu);push_byte(0xe7u);
goto jit_00b7;
}
jit_dfe8:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x10u]=RX;
goto jit_dfea;
}
jit_dfea:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x81u]=RA;
goto jit_dfec;
}
jit_dfec:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdfu);push_byte(0xeeu);
goto jit_00b7;
}
jit_dfef:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xdfu);push_byte(0xf1u);
goto jit_e07d;
}
jit_dff2:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;goto jit_dff7;}
RPC=0xdff4u;continue;
}
jit_dff7:{ /* LDX imm */
current_cycle+=2u;
RX=0x00u;N_FLAG=Z_FLAG=RX;
goto jit_dff9;
}
jit_dff9:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x11u]=RX;
goto jit_dffb;
}
jit_dffb:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x12u]=RX;
goto jit_dffd;
}
jit_dffd:{ /* JMP abs */
current_cycle+=3u;
goto jit_e007;
}
jit_e007:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xe0u);push_byte(0x09u);
goto jit_00b1;
}
jit_e00a:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e011;}
goto jit_e00c;
}
jit_e00c:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xe0u);push_byte(0x0eu);
goto jit_e07d;
}
jit_e00f:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e01c;}
goto jit_e011;
}
jit_e011:{ /* TAX imp */
current_cycle+=2u;
RX=RA;N_FLAG=Z_FLAG=RX;
goto jit_e012;
}
jit_e012:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xe0u);push_byte(0x14u);
goto jit_00b1;
}
jit_e015:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e012;}
goto jit_e017;
}
jit_e017:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xe0u);push_byte(0x19u);
goto jit_e07d;
}
jit_e01a:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;goto jit_e012;}
goto jit_e01c;
}
jit_e01c:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x24u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_e01e;
}
jit_e01e:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;RPC=0xe026u;continue;}
RPC=0xe020u;continue;
}
jit_e028:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_e03d;}
RPC=0xe02au;continue;
}
jit_e03d:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x82u]=RX;
goto jit_e03f;
}
jit_e03f:{ /* SEC imp */
current_cycle+=2u;
PFLAGS|=PFLAG_C;
goto jit_e040;
}
jit_e040:{ /* ORA zpg */
current_cycle+=3u;
RA|=zp_ram[0x14u];N_FLAG=Z_FLAG=RA;
goto jit_e042;
}
jit_e042:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0x28u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e044;
}
jit_e044:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_e049;}
goto jit_e046;
}
jit_e046:{ /* JMP abs */
current_cycle+=3u;
RPC=0xe11eu;continue;
}
jit_e049:{ /* BIT zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x14u];N_FLAG=jit_value;Z_FLAG=RA&jit_value;PFLAGS=(PFLAGS&~PFLAG_V)|(jit_value&PFLAG_V);
goto jit_e04b;
}
jit_e04b:{ /* BMI rel */
current_cycle+=2u;if(N_FLAG&128u){current_cycle+=1u;goto jit_e04f;}
goto jit_e04d;
}
jit_e04d:{ /* BVS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_V){current_cycle+=1u;goto jit_e046;}
goto jit_e04f;
}
jit_e04f:{ /* LDA imm */
current_cycle+=2u;
RA=0x00u;N_FLAG=Z_FLAG=RA;
goto jit_e051;
}
jit_e051:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x14u]=RA;
goto jit_e053;
}
jit_e053:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x69u];N_FLAG=Z_FLAG=RA;
goto jit_e055;
}
jit_e055:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0x6au];N_FLAG=Z_FLAG=RX;
goto jit_e057;
}
jit_e057:{ /* LDY imm */
current_cycle+=2u;
RY=0x00u;N_FLAG=Z_FLAG=RY;
goto jit_e059;
}
jit_e059:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x9cu]=RX;
RPC=0xe05bu;continue;
}
jit_e07d:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x41u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_e07f;
}
jit_e07f:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e086;}
goto jit_e081;
}
jit_e081:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0x5bu,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e083;
}
jit_e083:{ /* SEC imp */
current_cycle+=2u;
PFLAGS|=PFLAG_C;
goto jit_e084;
}
jit_e084:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0xa5u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e086;
}
jit_e086:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_e0de:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x9bu];N_FLAG=Z_FLAG=RA;
goto jit_e0e0;
}
jit_e0e0:{ /* CLC imp */
current_cycle+=2u;
PFLAGS&=(u8)~PFLAG_C;
goto jit_e0e1;
}
jit_e0e1:{ /* ADC imm */
current_cycle+=2u;
cpu_do_adc_op(&RA,0x02u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e0e3;
}
jit_e0e3:{ /* LDY zpg */
current_cycle+=3u;
RY=zp_ram[0x9cu];N_FLAG=Z_FLAG=RY;
goto jit_e0e5;
}
jit_e0e5:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e0e8;}
goto jit_e0e7;
}
jit_e0e7:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_e0e8;
}
jit_e0e8:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x83u]=RA;
goto jit_e0ea;
}
jit_e0ea:{ /* STY zpg */
current_cycle+=3u;
zp_ram[0x84u]=RY;
goto jit_e0ec;
}
jit_e0ec:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_e16d:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x9bu]=RX;
goto jit_e16f;
}
jit_e16f:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x9cu]=RA;
goto jit_e171;
}
jit_e171:{ /* CMP zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x6eu];N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_e173;
}
jit_e173:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_e179;}
goto jit_e175;
}
jit_e175:{ /* CPX zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x6du];N_FLAG=Z_FLAG=(u8)(RX-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RX>=jit_value);
goto jit_e177;
}
jit_e177:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xe1b8u;continue;}
goto jit_e179;
}
jit_e179:{ /* LDY imm */
current_cycle+=2u;
RY=0x00u;N_FLAG=Z_FLAG=RY;
goto jit_e17b;
}
jit_e17b:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x9bu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_e17d;
}
jit_e17d:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_e17e;
}
jit_e17e:{ /* CMP zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0x81u];N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_e180;
}
jit_e180:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_e188;}
goto jit_e182;
}
jit_e182:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x82u];N_FLAG=Z_FLAG=RA;
goto jit_e184;
}
jit_e184:{ /* CMP iny */
current_cycle+=5u;
u8 jit_zp=0x9bu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
u8 jit_value=read_byte(jit_address);N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_e186;
}
jit_e186:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xe19eu;continue;}
goto jit_e188;
}
jit_e188:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_e189;
}
jit_e189:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x9bu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_e18b;
}
jit_e18b:{ /* CLC imp */
current_cycle+=2u;
PFLAGS&=(u8)~PFLAG_C;
goto jit_e18c;
}
jit_e18c:{ /* ADC zpg */
current_cycle+=3u;
cpu_do_adc_op(&RA,zp_ram[0x9bu],&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e18e;
}
jit_e18e:{ /* TAX imp */
current_cycle+=2u;
RX=RA;N_FLAG=Z_FLAG=RX;
goto jit_e18f;
}
jit_e18f:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_e190;
}
jit_e190:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x9bu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_e192;
}
jit_e192:{ /* ADC zpg */
current_cycle+=3u;
cpu_do_adc_op(&RA,zp_ram[0x9cu],&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e194;
}
jit_e194:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e16d;}
RPC=0xe196u;continue;
}
jit_e2c0:{ /* TXA imp */
current_cycle+=2u;
RA=RX;N_FLAG=Z_FLAG=RA;
goto jit_e2c1;
}
jit_e2c1:{ /* ASL acc */
current_cycle+=2u;
u8 jit_value=RA;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1);
N_FLAG=Z_FLAG=jit_value;
RA=jit_value;
goto jit_e2c2;
}
jit_e2c2:{ /* TAX imp */
current_cycle+=2u;
RX=RA;N_FLAG=Z_FLAG=RX;
goto jit_e2c3;
}
jit_e2c3:{ /* TYA imp */
current_cycle+=2u;
RA=RY;N_FLAG=Z_FLAG=RA;
goto jit_e2c4;
}
jit_e2c4:{ /* ROL acc */
current_cycle+=2u;
u8 jit_value=RA;u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
RA=jit_value;
goto jit_e2c5;
}
jit_e2c5:{ /* TAY imp */
current_cycle+=2u;
RY=RA;N_FLAG=Z_FLAG=RY;
goto jit_e2c6;
}
jit_e2c6:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;RPC=0xe26cu;continue;}
goto jit_e2c8;
}
jit_e2c8:{ /* ASL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0xadu];
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0xadu]=jit_value;
goto jit_e2ca;
}
jit_e2ca:{ /* ROL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0xaeu];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
zp_ram[0xaeu]=jit_value;
goto jit_e2cc;
}
jit_e2cc:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e2d9;}
goto jit_e2ce;
}
jit_e2ce:{ /* CLC imp */
current_cycle+=2u;
PFLAGS&=(u8)~PFLAG_C;
goto jit_e2cf;
}
jit_e2cf:{ /* TXA imp */
current_cycle+=2u;
RA=RX;N_FLAG=Z_FLAG=RA;
goto jit_e2d0;
}
jit_e2d0:{ /* ADC zpg */
current_cycle+=3u;
cpu_do_adc_op(&RA,zp_ram[0x64u],&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e2d2;
}
jit_e2d2:{ /* TAX imp */
current_cycle+=2u;
RX=RA;N_FLAG=Z_FLAG=RX;
RPC=0xe2d3u;continue;
}
jit_e2d9:{ /* DEC zpg */
current_cycle+=5u;
u8 jit_value=(u8)(zp_ram[0x99u]-1u);N_FLAG=Z_FLAG=jit_value;
zp_ram[0x99u]=jit_value;
goto jit_e2db;
}
jit_e2db:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_e2c0;}
goto jit_e2dd;
}
jit_e2dd:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_e7f5:{ /* LSR zpx */
current_cycle+=6u;
u8 jit_value=zp_ram[(u8)(0x01u+RX)];
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1);
N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x01u+RX)]=jit_value;
goto jit_e7f7;
}
jit_e7f7:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xe7u);push_byte(0xf9u);
goto jit_e907;
}
jit_e7fa:{ /* BIT zpg */
current_cycle+=3u;
u8 jit_value=zp_ram[0xabu];N_FLAG=jit_value;Z_FLAG=RA&jit_value;PFLAGS=(PFLAGS&~PFLAG_V)|(jit_value&PFLAG_V);
goto jit_e7fc;
}
jit_e7fc:{ /* BPL rel */
current_cycle+=2u;if(!(N_FLAG&128u)){current_cycle+=2u;RPC=0xe855u;continue;}
goto jit_e7fe;
}
jit_e7fe:{ /* LDY imm */
current_cycle+=2u;
RY=0x9du;N_FLAG=Z_FLAG=RY;
goto jit_e800;
}
jit_e800:{ /* CPX imm */
current_cycle+=2u;
u8 jit_value=0xa5u;N_FLAG=Z_FLAG=(u8)(RX-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RX>=jit_value);
RPC=0xe802u;continue;
}
jit_e829:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;RPC=0xe82eu;continue;}
RPC=0xe82bu;continue;
}
jit_e832:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0x9eu];N_FLAG=Z_FLAG=RX;
goto jit_e834;
}
jit_e834:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_e880;}
goto jit_e836;
}
jit_e836:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0x9fu];N_FLAG=Z_FLAG=RX;
goto jit_e838;
}
jit_e838:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x9eu]=RX;
goto jit_e83a;
}
jit_e83a:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0xa0u];N_FLAG=Z_FLAG=RX;
goto jit_e83c;
}
jit_e83c:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x9fu]=RX;
goto jit_e83e;
}
jit_e83e:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0xa1u];N_FLAG=Z_FLAG=RX;
goto jit_e840;
}
jit_e840:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0xa0u]=RX;
goto jit_e842;
}
jit_e842:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0xacu];N_FLAG=Z_FLAG=RX;
goto jit_e844;
}
jit_e844:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0xa1u]=RX;
goto jit_e846;
}
jit_e846:{ /* STY zpg */
current_cycle+=3u;
zp_ram[0xacu]=RY;
goto jit_e848;
}
jit_e848:{ /* ADC imm */
current_cycle+=2u;
cpu_do_adc_op(&RA,0x08u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e84a;
}
jit_e84a:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x20u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_e84c;
}
jit_e84c:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_e832;}
goto jit_e84e;
}
jit_e84e:{ /* LDA imm */
current_cycle+=2u;
RA=0x00u;N_FLAG=Z_FLAG=RA;
goto jit_e850;
}
jit_e850:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x9du]=RA;
goto jit_e852;
}
jit_e852:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa2u]=RA;
goto jit_e854;
}
jit_e854:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_e874:{ /* ADC imm */
current_cycle+=2u;
cpu_do_adc_op(&RA,0x01u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e876;
}
jit_e876:{ /* ASL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0xacu];
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0xacu]=jit_value;
goto jit_e878;
}
jit_e878:{ /* ROL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0xa1u];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
zp_ram[0xa1u]=jit_value;
goto jit_e87a;
}
jit_e87a:{ /* ROL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0xa0u];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
zp_ram[0xa0u]=jit_value;
goto jit_e87c;
}
jit_e87c:{ /* ROL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x9fu];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x9fu]=jit_value;
goto jit_e87e;
}
jit_e87e:{ /* ROL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x9eu];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x9eu]=jit_value;
goto jit_e880;
}
jit_e880:{ /* BPL rel */
current_cycle+=2u;if(!(N_FLAG&128u)){current_cycle+=1u;goto jit_e874;}
goto jit_e882;
}
jit_e882:{ /* SEC imp */
current_cycle+=2u;
PFLAGS|=PFLAG_C;
goto jit_e883;
}
jit_e883:{ /* SBC zpg */
current_cycle+=3u;
cpu_do_sbc_op(&RA,zp_ram[0x9du],&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e885;
}
jit_e885:{ /* BCS rel */
current_cycle+=2u;if(PFLAGS&PFLAG_C){current_cycle+=1u;goto jit_e84e;}
goto jit_e887;
}
jit_e887:{ /* EOR imm */
current_cycle+=2u;
RA^=0xffu;N_FLAG=Z_FLAG=RA;
RPC=0xe889u;continue;
}
jit_e88d:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e89d;}
goto jit_e88f;
}
jit_e88f:{ /* INC zpg */
current_cycle+=5u;
u8 jit_value=(u8)(zp_ram[0x9du]+1u);N_FLAG=Z_FLAG=jit_value;
zp_ram[0x9du]=jit_value;
goto jit_e891;
}
jit_e891:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xe8d5u;continue;}
goto jit_e893;
}
jit_e893:{ /* ROR zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x9eu];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x9eu]=jit_value;
goto jit_e895;
}
jit_e895:{ /* ROR zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x9fu];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x9fu]=jit_value;
RPC=0xe897u;continue;
}
jit_e89d:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_e8dc:{ /* LDY zpx */
current_cycle+=4u;
RY=zp_ram[(u8)(0x04u+RX)];N_FLAG=Z_FLAG=RY;
goto jit_e8de;
}
jit_e8de:{ /* STY zpg */
current_cycle+=3u;
zp_ram[0xacu]=RY;
goto jit_e8e0;
}
jit_e8e0:{ /* LDY zpx */
current_cycle+=4u;
RY=zp_ram[(u8)(0x03u+RX)];N_FLAG=Z_FLAG=RY;
goto jit_e8e2;
}
jit_e8e2:{ /* STY zpx */
current_cycle+=4u;
zp_ram[(u8)(0x04u+RX)]=RY;
goto jit_e8e4;
}
jit_e8e4:{ /* LDY zpx */
current_cycle+=4u;
RY=zp_ram[(u8)(0x02u+RX)];N_FLAG=Z_FLAG=RY;
goto jit_e8e6;
}
jit_e8e6:{ /* STY zpx */
current_cycle+=4u;
zp_ram[(u8)(0x03u+RX)]=RY;
goto jit_e8e8;
}
jit_e8e8:{ /* LDY zpx */
current_cycle+=4u;
RY=zp_ram[(u8)(0x01u+RX)];N_FLAG=Z_FLAG=RY;
goto jit_e8ea;
}
jit_e8ea:{ /* STY zpx */
current_cycle+=4u;
zp_ram[(u8)(0x02u+RX)]=RY;
goto jit_e8ec;
}
jit_e8ec:{ /* LDY zpg */
current_cycle+=3u;
RY=zp_ram[0xa4u];N_FLAG=Z_FLAG=RY;
goto jit_e8ee;
}
jit_e8ee:{ /* STY zpx */
current_cycle+=4u;
zp_ram[(u8)(0x01u+RX)]=RY;
goto jit_e8f0;
}
jit_e8f0:{ /* ADC imm */
current_cycle+=2u;
cpu_do_adc_op(&RA,0x08u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e8f2;
}
jit_e8f2:{ /* BMI rel */
current_cycle+=2u;if(N_FLAG&128u){current_cycle+=1u;goto jit_e8dc;}
goto jit_e8f4;
}
jit_e8f4:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_e8dc;}
goto jit_e8f6;
}
jit_e8f6:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0x08u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e8f8;
}
jit_e8f8:{ /* TAY imp */
current_cycle+=2u;
RY=RA;N_FLAG=Z_FLAG=RY;
goto jit_e8f9;
}
jit_e8f9:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0xacu];N_FLAG=Z_FLAG=RA;
RPC=0xe8fbu;continue;
}
jit_e8fd:{ /* ASL zpx */
current_cycle+=6u;
u8 jit_value=zp_ram[(u8)(0x01u+RX)];
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1);
N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x01u+RX)]=jit_value;
goto jit_e8ff;
}
jit_e8ff:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e903;}
goto jit_e901;
}
jit_e901:{ /* INC zpx */
current_cycle+=6u;
u8 jit_value=(u8)(zp_ram[(u8)(0x01u+RX)]+1u);N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x01u+RX)]=jit_value;
goto jit_e903;
}
jit_e903:{ /* ROR zpx */
current_cycle+=6u;
u8 jit_value=zp_ram[(u8)(0x01u+RX)];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x01u+RX)]=jit_value;
goto jit_e905;
}
jit_e905:{ /* ROR zpx */
current_cycle+=6u;
u8 jit_value=zp_ram[(u8)(0x01u+RX)];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x01u+RX)]=jit_value;
goto jit_e907;
}
jit_e907:{ /* ROR zpx */
current_cycle+=6u;
u8 jit_value=zp_ram[(u8)(0x02u+RX)];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x02u+RX)]=jit_value;
goto jit_e909;
}
jit_e909:{ /* ROR zpx */
current_cycle+=6u;
u8 jit_value=zp_ram[(u8)(0x03u+RX)];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x03u+RX)]=jit_value;
goto jit_e90b;
}
jit_e90b:{ /* ROR zpx */
current_cycle+=6u;
u8 jit_value=zp_ram[(u8)(0x04u+RX)];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[(u8)(0x04u+RX)]=jit_value;
goto jit_e90d;
}
jit_e90d:{ /* ROR acc */
current_cycle+=2u;
u8 jit_value=RA;u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
RA=jit_value;
goto jit_e90e;
}
jit_e90e:{ /* INY imp */
current_cycle+=2u;
RY++;N_FLAG=Z_FLAG=RY;
goto jit_e90f;
}
jit_e90f:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=2u;goto jit_e8fd;}
goto jit_e911;
}
jit_e911:{ /* CLC imp */
current_cycle+=2u;
PFLAGS&=(u8)~PFLAG_C;
goto jit_e912;
}
jit_e912:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_e9b9:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_e9d4;}
goto jit_e9bb;
}
jit_e9bb:{ /* CLC imp */
current_cycle+=2u;
PFLAGS&=(u8)~PFLAG_C;
goto jit_e9bc;
}
jit_e9bc:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x65u];N_FLAG=Z_FLAG=RA;
goto jit_e9be;
}
jit_e9be:{ /* ADC zpg */
current_cycle+=3u;
cpu_do_adc_op(&RA,zp_ram[0xa9u],&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_e9c0;
}
jit_e9c0:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x65u]=RA;
RPC=0xe9c2u;continue;
}
jit_e9d4:{ /* ROR zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x62u];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x62u]=jit_value;
goto jit_e9d6;
}
jit_e9d6:{ /* ROR zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x63u];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x63u]=jit_value;
goto jit_e9d8;
}
jit_e9d8:{ /* ROR zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x64u];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x64u]=jit_value;
goto jit_e9da;
}
jit_e9da:{ /* ROR zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0x65u];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0x65u]=jit_value;
goto jit_e9dc;
}
jit_e9dc:{ /* ROR zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0xacu];u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)|(jit_carry?128u:0u);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0xacu]=jit_value;
goto jit_e9de;
}
jit_e9de:{ /* TYA imp */
current_cycle+=2u;
RA=RY;N_FLAG=Z_FLAG=RA;
goto jit_e9df;
}
jit_e9df:{ /* LSR acc */
current_cycle+=2u;
u8 jit_value=RA;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1);
N_FLAG=Z_FLAG=jit_value;
RA=jit_value;
goto jit_e9e0;
}
jit_e9e0:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;RPC=0xe9b8u;continue;}
goto jit_e9e2;
}
jit_e9e2:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_ea39:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xeau);push_byte(0x3bu);
goto jit_eb63;
}
jit_ea3c:{ /* TAX imp */
current_cycle+=2u;
RX=RA;N_FLAG=Z_FLAG=RX;
goto jit_ea3d;
}
jit_ea3d:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_ea4f;}
goto jit_ea3f;
}
jit_ea3f:{ /* CLC imp */
current_cycle+=2u;
PFLAGS&=(u8)~PFLAG_C;
goto jit_ea40;
}
jit_ea40:{ /* ADC imm */
current_cycle+=2u;
cpu_do_adc_op(&RA,0x02u,&N_FLAG,&Z_FLAG,&PFLAGS);
RPC=0xea42u;continue;
}
jit_ea4f:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_eaf9:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x5eu]=RA;
goto jit_eafb;
}
jit_eafb:{ /* STY zpg */
current_cycle+=3u;
zp_ram[0x5fu]=RY;
goto jit_eafd;
}
jit_eafd:{ /* LDY imm */
current_cycle+=2u;
RY=0x04u;N_FLAG=Z_FLAG=RY;
goto jit_eaff;
}
jit_eaff:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x5eu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_eb01;
}
jit_eb01:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa1u]=RA;
goto jit_eb03;
}
jit_eb03:{ /* DEY imp */
current_cycle+=2u;
RY--;N_FLAG=Z_FLAG=RY;
goto jit_eb04;
}
jit_eb04:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x5eu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_eb06;
}
jit_eb06:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa0u]=RA;
goto jit_eb08;
}
jit_eb08:{ /* DEY imp */
current_cycle+=2u;
RY--;N_FLAG=Z_FLAG=RY;
goto jit_eb09;
}
jit_eb09:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x5eu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_eb0b;
}
jit_eb0b:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x9fu]=RA;
goto jit_eb0d;
}
jit_eb0d:{ /* DEY imp */
current_cycle+=2u;
RY--;N_FLAG=Z_FLAG=RY;
goto jit_eb0e;
}
jit_eb0e:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x5eu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_eb10;
}
jit_eb10:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa2u]=RA;
goto jit_eb12;
}
jit_eb12:{ /* ORA imm */
current_cycle+=2u;
RA|=0x80u;N_FLAG=Z_FLAG=RA;
goto jit_eb14;
}
jit_eb14:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x9eu]=RA;
goto jit_eb16;
}
jit_eb16:{ /* DEY imp */
current_cycle+=2u;
RY--;N_FLAG=Z_FLAG=RY;
goto jit_eb17;
}
jit_eb17:{ /* LDA iny */
current_cycle+=5u;
u8 jit_zp=0x5eu;u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);
u16 jit_address=(u16)(jit_base+RY);
current_cycle+=((jit_base&255u)+RY>255u);
RA=read_byte(jit_address);N_FLAG=Z_FLAG=RA;
goto jit_eb19;
}
jit_eb19:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0x9du]=RA;
goto jit_eb1b;
}
jit_eb1b:{ /* STY zpg */
current_cycle+=3u;
zp_ram[0xacu]=RY;
goto jit_eb1d;
}
jit_eb1d:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_eb59:{ /* LDA zpx */
current_cycle+=4u;
RA=zp_ram[(u8)(0xa4u+RX)];N_FLAG=Z_FLAG=RA;
goto jit_eb5b;
}
jit_eb5b:{ /* STA zpx */
current_cycle+=4u;
zp_ram[(u8)(0x9cu+RX)]=RA;
goto jit_eb5d;
}
jit_eb5d:{ /* DEX imp */
current_cycle+=2u;
RX--;N_FLAG=Z_FLAG=RX;
goto jit_eb5e;
}
jit_eb5e:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_eb59;}
goto jit_eb60;
}
jit_eb60:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0xacu]=RX;
goto jit_eb62;
}
jit_eb62:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_eb63:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xebu);push_byte(0x65u);
goto jit_eb72;
}
jit_eb66:{ /* LDX imm */
current_cycle+=2u;
RX=0x06u;N_FLAG=Z_FLAG=RX;
goto jit_eb68;
}
jit_eb68:{ /* LDA zpx */
current_cycle+=4u;
RA=zp_ram[(u8)(0x9cu+RX)];N_FLAG=Z_FLAG=RA;
goto jit_eb6a;
}
jit_eb6a:{ /* STA zpx */
current_cycle+=4u;
zp_ram[(u8)(0xa4u+RX)]=RA;
goto jit_eb6c;
}
jit_eb6c:{ /* DEX imp */
current_cycle+=2u;
RX--;N_FLAG=Z_FLAG=RX;
goto jit_eb6d;
}
jit_eb6d:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_eb68;}
goto jit_eb6f;
}
jit_eb6f:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0xacu]=RX;
goto jit_eb71;
}
jit_eb71:{ /* RTS imp */
current_cycle+=6u;
u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;
}
jit_eb72:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x9du];N_FLAG=Z_FLAG=RA;
goto jit_eb74;
}
jit_eb74:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;goto jit_eb71;}
goto jit_eb76;
}
jit_eb76:{ /* ASL zpg */
current_cycle+=5u;
u8 jit_value=zp_ram[0xacu];
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1);
N_FLAG=Z_FLAG=jit_value;
zp_ram[0xacu]=jit_value;
goto jit_eb78;
}
jit_eb78:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_eb71;}
goto jit_eb7a;
}
jit_eb7a:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xebu);push_byte(0x7cu);
RPC=0xe8c6u;continue;
}
jit_eb7d:{ /* BNE rel */
current_cycle+=2u;if(Z_FLAG){current_cycle+=1u;goto jit_eb71;}
RPC=0xeb7fu;continue;
}
jit_eb9b:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0x9eu];N_FLAG=Z_FLAG=RA;
goto jit_eb9d;
}
jit_eb9d:{ /* EOR imm */
current_cycle+=2u;
RA^=0xffu;N_FLAG=Z_FLAG=RA;
goto jit_eb9f;
}
jit_eb9f:{ /* ROL acc */
current_cycle+=2u;
u8 jit_value=RA;u8 jit_carry=PFLAGS&PFLAG_C;
PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)|jit_carry;
N_FLAG=Z_FLAG=jit_value;
RA=jit_value;
goto jit_eba0;
}
jit_eba0:{ /* LDA imm */
current_cycle+=2u;
RA=0x00u;N_FLAG=Z_FLAG=RA;
goto jit_eba2;
}
jit_eba2:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa1u]=RA;
goto jit_eba4;
}
jit_eba4:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa0u]=RA;
goto jit_eba6;
}
jit_eba6:{ /* STX zpg */
current_cycle+=3u;
zp_ram[0x9du]=RX;
goto jit_eba8;
}
jit_eba8:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xacu]=RA;
goto jit_ebaa;
}
jit_ebaa:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xa2u]=RA;
goto jit_ebac;
}
jit_ebac:{ /* JMP abs */
current_cycle+=3u;
goto jit_e829;
}
jit_ec4e:{ /* STY zpx */
current_cycle+=4u;
zp_ram[(u8)(0x99u+RX)]=RY;
goto jit_ec50;
}
jit_ec50:{ /* DEX imp */
current_cycle+=2u;
RX--;N_FLAG=Z_FLAG=RX;
goto jit_ec51;
}
jit_ec51:{ /* BPL rel */
current_cycle+=2u;if(!(N_FLAG&128u)){current_cycle+=1u;goto jit_ec4e;}
goto jit_ec53;
}
jit_ec53:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;goto jit_ec64;}
RPC=0xec55u;continue;
}
jit_ec61:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xecu);push_byte(0x63u);
goto jit_00b1;
}
jit_ec64:{ /* BCC rel */
current_cycle+=2u;if(!(PFLAGS&PFLAG_C)){current_cycle+=1u;RPC=0xecc1u;continue;}
goto jit_ec66;
}
jit_ec66:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x2eu;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
goto jit_ec68;
}
jit_ec68:{ /* BEQ rel */
current_cycle+=2u;if(!Z_FLAG){current_cycle+=1u;RPC=0xec98u;continue;}
goto jit_ec6a;
}
jit_ec6a:{ /* CMP imm */
current_cycle+=2u;
u8 jit_value=0x45u;N_FLAG=Z_FLAG=(u8)(RA-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|(RA>=jit_value);
RPC=0xec6cu;continue;
}
jit_ecc8:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xecu);push_byte(0xcau);
goto jit_ea39;
}
jit_eccb:{ /* PLA imp */
current_cycle+=4u;
RA=pop_byte;N_FLAG=Z_FLAG=RA;
goto jit_eccc;
}
jit_eccc:{ /* SEC imp */
current_cycle+=2u;
PFLAGS|=PFLAG_C;
goto jit_eccd;
}
jit_eccd:{ /* SBC imm */
current_cycle+=2u;
cpu_do_sbc_op(&RA,0x30u,&N_FLAG,&Z_FLAG,&PFLAGS);
goto jit_eccf;
}
jit_eccf:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xecu);push_byte(0xd1u);
RPC=0xecd5u;continue;
}
jit_ecd2:{ /* JMP abs */
current_cycle+=3u;
goto jit_ec61;
}
jit_ecd6:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xecu);push_byte(0xd8u);
goto jit_eb63;
}
jit_ecd9:{ /* PLA imp */
current_cycle+=4u;
RA=pop_byte;N_FLAG=Z_FLAG=RA;
goto jit_ecda;
}
jit_ecda:{ /* JSR abs */
current_cycle+=6u;
push_byte(0xecu);push_byte(0xdcu);
RPC=0xeb93u;continue;
}
jit_ecdd:{ /* LDA zpg */
current_cycle+=3u;
RA=zp_ram[0xaau];N_FLAG=Z_FLAG=RA;
goto jit_ecdf;
}
jit_ecdf:{ /* EOR zpg */
current_cycle+=3u;
RA^=zp_ram[0xa2u];N_FLAG=Z_FLAG=RA;
goto jit_ece1;
}
jit_ece1:{ /* STA zpg */
current_cycle+=3u;
zp_ram[0xabu]=RA;
goto jit_ece3;
}
jit_ece3:{ /* LDX zpg */
current_cycle+=3u;
RX=zp_ram[0x9du];N_FLAG=Z_FLAG=RX;
RPC=0xece5u;continue;
}
