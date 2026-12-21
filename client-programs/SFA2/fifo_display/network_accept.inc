/* Portable reference for the assembly reply validator. */
__attribute__((noinline)) void NetworkAccept(uint8_t n){
uint8_t *v=un_uart.serial.rx.data;
if(v[0]!=UM_REPLY)return;
#if SFA2_ROLLBACK
if((network.phase==UMP_WAIT||network.phase==NET_SETTLE) && v[2]==UM_REPAIR && n==5 &&
   v[4] && v[4]<=4 && (uint8_t)(network.frame-v[3])==v[4]){
    network.resume=network.phase;network.phase=NET_REPAIR;return;
}
#endif
if((v[2]&(UM_OK|UM_ERROR|UM_REPAIR))!=UM_OK){
    if(!v[2] && network.phase==NET_CHECK){network.phase=NET_RECHECK;return;}
    if(!v[2] && network.phase==NET_NAME){network.count=0;network.phase=NET_NAME_READY;return;}
    network.error=n==4?v[3]:1;network.phase=UMP_FAILED;return;
}
if(network.phase==NET_NAME){network.count=n;network.phase=NET_NAME_READY;}
#if SFA2_ROLLBACK
else if(network.phase==NET_REPLAY && n>=9 && v[3]==network.frame &&
        v[4] && v[4]<=4 && n==5+4*v[4])network.phase=NET_REPLAY_RUN;
#endif
else if(n==3 && (network.phase==NET_FENCE||network.phase==NET_CHECK
#if SFA2_ROLLBACK
                ||network.phase==NET_SETTLE||network.phase==NET_REPLAY
#endif
                ))network.phase++;
else if(network.phase==UMP_WAIT && n==7)network.phase=UMP_RUN;
else if(network.phase==UMP_CONNECT && n==10 &&
        (v[3]==1||v[3]==2) && v[4]==3 && v[5]==2){network.seat=v[3]-1;network.phase=UMP_ROOM;}
else{network.error=1;network.phase=UMP_FAILED;}
}
