"""Bounded UNOS GUI and native Radio commands on the existing Room TLS link.
Room enforces radio.use for tunnel 1 independently of UNOS's ssh.use.
"""
class UnosCommands:
    def __init__(self):
        self.pending=bytearray()
        self.identified=False

    def feed(self,data):
        self.pending.extend(data)
        out=bytearray()
        while self.pending:
            tag=self.pending[0]
            if tag==0x37:size=1
            elif tag==0x20:
                size=14
                if len(self.pending)<size:break
                if self.pending[:size]!=b'\x20UNOS0001\x26\0\0\x35\0':
                    raise ValueError('Invalid UNOS identity')
                self.identified=True
            elif tag==0xf9 and self.identified:
                if len(self.pending)<2:break
                if not 8<=self.pending[1]<=24:raise ValueError('Invalid UNOS frame')
                size=2+self.pending[1]
            elif tag==0xf1 and self.identified:
                if len(self.pending)<2:break
                if not 1<=self.pending[1]<=24:raise ValueError('Invalid UNOS Radio frame')
                size=2+self.pending[1]
            else:raise ValueError('Unsupported UNOS command')
            if len(self.pending)<size:break
            if tag==0xf1:
                command=bytes(self.pending[2:size])
                simple=(b'Hello 5 0FFF',b'Buttons',b'Settings',b'SetFrameSamples 240',b'G\0',b'Pause',b'Resume',b'Stop')
                number=command[10:] if command.startswith(b'SetVolume ') else b''
                if not (command in simple or command in tuple(b'ButtonPlay '+str(i).encode() for i in range(1,7)) or
                        len(command)==16 and command[0]==ord('B') or
                        number.isdigit() and len(number)<=3 and int(number)<=150):
                    raise ValueError('Unsupported UNOS Radio command')
            out.extend(self.pending[:size]);del self.pending[:size]
        return bytes(out)
