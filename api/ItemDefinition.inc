// SPDX-License-Identifier: MPL-2.0
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

namespace itemDefinition {
using Result=HybridLookupResult;
constexpr uint32_t bytes=0x1a0, useFlags=0x150, noConsume=2;
using Row=std::array<uint32_t,bytes/4>;
Result decode(const void* row,uint32_t n,HybridItemTraits* out){
 if(!row||n!=bytes||!out||out->size<sizeof(*out))return Result::InvalidArgument;
 Row r{};std::memcpy(r.data(),row,bytes);
 if(!r[0]||r[0]>=0xffff)return Result::InvalidData;
 *out={sizeof(*out),r[0],r[1]&255u,r[0x158/4],(r[useFlags/4]&noConsume)?1u:0u};
 return Result::Ready;
}
Result derive(const void* source,uint32_t n,uint32_t enabled,void* dest,uint32_t capacity){
 if(!dest||!source||capacity<bytes||n!=bytes||enabled>1)return Result::InvalidArgument;
 auto x=uintptr_t(source),y=uintptr_t(dest);
 if((x>y?x-y:y-x)<bytes)return Result::InvalidArgument;
 Row r{};std::memcpy(r.data(),source,bytes);
 HybridItemTraits t{sizeof t};auto rc=decode(r.data(),bytes,&t);
 if(rc!=Result::Ready)return rc;
 auto& flags=r[useFlags/4];flags=(flags&~noConsume)|(enabled?noConsume:0);
 std::memcpy(dest,r.data(),bytes);return Result::Ready;
}
Result keyItem(const void* source,uint32_t n,void* dest,uint32_t capacity){
 if(!dest||!source||capacity<bytes||n!=bytes)return Result::InvalidArgument;
 auto x=uintptr_t(source),y=uintptr_t(dest);
 if((x>y?x-y:y-x)<bytes)return Result::InvalidArgument;
 Row r{};std::memcpy(r.data(),source,bytes);
 HybridItemTraits t{sizeof t};auto rc=decode(r.data(),bytes,&t);
 if(rc!=Result::Ready)return rc;
 r[1]=(r[1]&~255u)|HybridKeyItemCategory;
 std::memcpy(dest,r.data(),bytes);return Result::Ready;
}
const HybridItemDefinitions service{sizeof(HybridItemDefinitions),1,bytes,0,decode,derive,keyItem};
}
