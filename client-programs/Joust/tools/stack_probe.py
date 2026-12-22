"""Canary the application's free stack at main, before SD/audio loading."""
class StackProbe:
    def __init__(self, api, symbols, guard):
        self.api=api
        api.command(f'RUN_TO {symbols["main"]//2}');api.wait()
        self.end=symbols['_end']&65535
        self.sp=api.command('READ_REGS')['sp']
        self.guard=guard
        assert 1<=guard<=self.sp-self.end+1,(guard,self.end,self.sp)
        # AVR SP points to the next free byte; preserve all live stack above it.
        api.command(f'WRITE_MEM SRAM {self.end&4095} '+' '.join(['165']*(self.sp-self.end+1)))
        lo=self.end&4095;hi=(self.end+guard-1)&4095
        api.command(f'WATCH SET 0 SRAM W {lo} {min(4095,lo+guard-1)}')
        if hi<lo:api.command(f'WATCH SET 1 SRAM W 0 {hi}')

    def result(self):
        assert not self.api.command('WATCH HIT').get('hit'),'Application stack guard overwritten'
        data=self.api.memory('SRAM',self.end,self.sp-self.end+1)
        untouched=next((i for i,v in enumerate(data) if v!=165),len(data))
        assert untouched>=self.guard,(untouched,self.guard)
        return dict(stack_guard=self.guard,stack_available=0x1100-self.end,
                    peak_stack=0x1100-self.end-untouched,untouched_stack=untouched,
                    stack_measured_from_main=True)
