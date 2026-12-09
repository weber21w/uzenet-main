int main(void)
{
    mbedtls_ssl_context s={0};unsigned char seed[8]={1,2,3,4,5,6,7,8},msg[17]={0};
    assert(!esp_mbedtls_setup_tx_buffer(&s));memcpy(s.out_ctr,seed,8);
    mbedtls_ssl_context before=s;unsigned free_before=frees;
    fail_at=allocations+1;errno=0;
    int result=esp_mbedtls_add_tx_buffer(&s,0);
    assert(result==MBEDTLS_ERR_SSL_ALLOC_FAILED && errno==ENOMEM);
#ifdef EXPECT_BROKEN
    (void)before;
    assert(!s.out_buf && frees==free_before+1);
#else
    assert(!memcmp(&s,&before,sizeof(s)) && frees==free_before);
#ifndef NO_TRACE_HOOK
    assert(trace_site==1 && trace_bytes>2048);
#endif
#endif
    fail_at=0;assert(!esp_mbedtls_add_tx_buffer(&s,0));
#ifdef EXPECT_BROKEN
    assert(memcmp(s.out_ctr,seed,8));
#else
    assert(!memcmp(s.out_ctr,seed,8));
#endif
    /* The simulated real write succeeds. Failure of the subsequent optional
     * idle allocation must not change that result or lose the new counter. */
    unsigned sent_before=bytes_sent;before=s;fail_at=allocations+1;
    result=__wrap_mbedtls_ssl_write(&s,msg,sizeof msg);
    assert(bytes_sent==sent_before+17);
#ifdef EXPECT_BROKEN
    assert(result==MBEDTLS_ERR_SSL_ALLOC_FAILED && !s.out_buf);
    puts("REPRODUCED baseline: lost TX counter on growth failure and successful write masked by idle-allocation failure");
#else
    assert(result==17 && s.out_buf==before.out_buf && s.out_ctr[7]==9);
#ifndef NO_TRACE_HOOK
    assert(trace_site==2 && trace_bytes==SSL_BUF_HEAD_OFFSET_SIZE+TX_IDLE_BUFFER_SIZE);
#endif
    /* Retry through the retained full buffer, then shrink successfully. */
    fail_at=0;assert(__wrap_mbedtls_ssl_write(&s,msg,sizeof msg)==17);
    assert(s.out_ctr[7]==10 && esp_mbedtls_get_buf_state(s.out_buf)==ESP_MBEDTLS_SSL_BUF_NO_CACHED);
    /* Inject failures at every allocation position in a repeated workload.
     * No failed growth may mutate context/counter; no optional shrink may
     * erase bytes already accepted by the real writer. */
    for(unsigned i=0;i<400;i++){
        before=s;unsigned counter=s.out_ctr[7];sent_before=bytes_sent;
        fail_at=allocations+1+(i%3);
        result=__wrap_mbedtls_ssl_write(&s,msg,sizeof msg);
        if(result==MBEDTLS_ERR_SSL_ALLOC_FAILED){
            assert(bytes_sent==sent_before && !memcmp(&s,&before,sizeof(s)));
            fail_at=0;result=__wrap_mbedtls_ssl_write(&s,msg,sizeof msg);
        }
        assert(result==17 && bytes_sent==sent_before+17 && s.out_ctr[7]==(unsigned char)(counter+1));
    }
    /* Real errors/short writes remain unchanged, including failed cleanup. */
    int results[]={-123,-0x6900,0,7};
    for(unsigned i=0;i<sizeof(results)/sizeof(results[0]);i++){
        fail_at=0;assert(!esp_mbedtls_add_tx_buffer(&s,0));
        real_result=results[i];fail_at=allocations+1;
        assert(__wrap_mbedtls_ssl_write(&s,msg,sizeof msg)==real_result);
    }
    fail_at=0;assert(!esp_mbedtls_add_tx_buffer(&s,0));
    keep_pending=33;real_result=-0x6900;before=s;free_before=frees;unsigned alloc_before=allocations;
    assert(__wrap_mbedtls_ssl_write(&s,msg,sizeof msg)==real_result);
    assert(s.out_buf==before.out_buf && frees==free_before && allocations==alloc_before);
#ifdef RETAIN_TX
    /* During playback, allocation failure must not recur on each feedback
     * write. Reserve the established connection's full TX block and test
     * with every future allocator call forced to fail. */
    s.state=MBEDTLS_SSL_HANDSHAKE_OVER;s.out_left=keep_pending=0;real_result=17;
    before=s;alloc_before=allocations;free_before=frees;fail_at=allocations+1;
    for(unsigned i=0;i<1000;i++){
        unsigned counter=s.out_ctr[7];
        assert(__wrap_mbedtls_ssl_write(&s,msg,sizeof msg)==17);
        assert(s.out_buf==before.out_buf && s.out_ctr[7]==(unsigned char)(counter+1));
    }
    assert(allocations==alloc_before && frees==free_before);
    for(unsigned i=0;i<sizeof(results)/sizeof(results[0]);i++){
        real_result=results[i];assert(__wrap_mbedtls_ssl_write(&s,msg,sizeof msg)==real_result);
        assert(s.out_buf==before.out_buf && allocations==alloc_before && frees==free_before);
    }
    /* Re-entering handshake still permits its original dynamic reclamation. */
    s.state=0;fail_at=0;assert(!esp_mbedtls_free_tx_buffer(&s));
    assert(esp_mbedtls_get_buf_state(s.out_buf)==ESP_MBEDTLS_SSL_BUF_NO_CACHED);
    puts("PASS:1000 established TX writes allocate/free nothing, retain counters and error results;handshake reclamation preserved");
#endif
    esp_mbedtls_free_buf(s.out_buf);s.out_buf=NULL;
    assert(allocations && frees);
    puts("PASS: actual SDK TX growth/shrink failure atomicity, saved counters, completed/short/error writes, pending records and allocation fault sequences");
#endif
    return 0;
}
