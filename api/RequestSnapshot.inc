// Request boundaries only. Never publish a motion pointer or call game code.
HybridRequestState snapshotRequest(void* motion,uint64_t actor){
    HybridRequestState s{};
    s.tick=GetTickCount64();s.thread=GetCurrentThreadId();
    LARGE_INTEGER q{};QueryPerformanceCounter(&q);s.counter=q.QuadPart;
    auto m=uintptr_t(motion);
    uintptr_t owner{},act{};
    if(!actor || !inventory::read(m+0x50,&owner,sizeof owner) || owner!=actor)return s;
    struct Fields {uint32_t item,slot,quantity;uint8_t flags,ready;};
    Fields f{};
    static_assert(offsetof(Fields,ready)==13);
    if(inventory::read(m+0x448,&f,14)){
        s.valid|=1;s.item=f.item;s.slot=f.slot;s.ready=f.ready;
    }
    uint32_t code{};
    if(inventory::read(m+0x58,&act,sizeof act) && inventory::read(act,&code,sizeof code)){
        s.valid|=2;s.action=code;
    }
    return s;
}
