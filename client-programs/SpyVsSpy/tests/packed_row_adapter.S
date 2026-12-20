/* Qualification adapter for field_pair_video_fixture.S. Its current source
 * Y is in r16. Production scheduling/bus ownership is not implemented here.
 */
.section .text.spy_sparse_pairs_read,"ax",@progbits
.global spy_sparse_pairs_read
spy_sparse_pairs_read:
    push r14
    push r15
    movw r14,r24
    call spy_sparse_packet_read
    tst r24
    brne .Lpacked_adapter_done
    ldi r26,lo8(spy_packed_lengths)
    ldi r27,hi8(spy_packed_lengths)
    ldi r18,lo8(spy_pair_row1)
    ldi r19,hi8(spy_pair_row1)
    cp r14,r18
    cpc r15,r19
    brne .Lpacked_adapter_length
    adiw r26,1
.Lpacked_adapter_length:
    st X,r22
    clr r24
.Lpacked_adapter_done:
    pop r15
    pop r14
    ret
