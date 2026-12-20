#pragma once
struct MemoryRanges {void AddHandler(MemoryOperation,uint16_t,uint16_t=0){} };
class INesMemoryHandler {
public:
    virtual void GetMemoryRanges(MemoryRanges&)=0;
    virtual uint8_t ReadRam(uint16_t)=0;
    virtual void WriteRam(uint16_t,uint8_t)=0;
};
