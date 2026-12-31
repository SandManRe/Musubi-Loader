// SPDX-License-Identifier: MPL-2.0
// Synchronous snapshot of the calling package's validated, uncompressed bytes.
// Copy metadata under the host lock, perform disk I/O without holding it.
uint32_t copyResource(void* token,const char* name,void* out,uint32_t capacity) try {
    Record row{};
    {
        std::lock_guard lock(gate);
        auto e=live(token);
        auto state=phase.load();
        if(!e||(state!=State::Armed&&state!=State::Dispatching&&state!=State::Transferred))return 0;
        auto it=batches.find(e->id);
        if(it==batches.end())return 0;
        auto key=normalize(name);
        for(const auto& r:it->second.rows)if(r.name==key){row=r;break;}
    }
    if(!row.bytes)return 0;
    if(!out)return capacity?0:row.bytes;
    if(capacity<row.bytes)return 0;
    auto data=cache::read(cache::payload,64<<20,row.offset,row.bytes);
    if(cache::digest(data)!=row.digest)return 0;
    memcpy(out,data.data(),row.bytes);
    return row.bytes;
}catch(...){return 0;}
