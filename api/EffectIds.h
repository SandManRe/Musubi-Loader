#pragma once
#include <array>
#include <cstdint>
namespace effectIds {
using Word=uint32_t;
struct Pair{Word event{},visual{};};
using Row=std::array<Word,9>;
using Index=std::array<Word,6>;
constexpr Row expected{1,0x447a0000,0,0,0,~0u,~0u,~0u,~0u};
constexpr Word bucket(Word key){
    Word x=key*9u&0x7fffffffu;
    x^=x>>11;
    return (((key>>16)+x*32769u)&0x7fffffffu)%3;
}
constexpr Index makeIndex(Word key){
    Index idx{~0u,~0u,~0u,~0u,~0u,~0u};
    auto offset=2*bucket(key);
    idx[offset]=key;idx[offset+1]=0;
    return idx;
}
// One pair per pack in this pilot. Host-assigned keys partition the search space.
template<class Free> Pair choose(Word key,Free available){
    if(key<0xff40||key>=0xff80)return {};
    const Word start=780000+(key-0xff40)*64;
    for(Word i=0;i<32;++i){
        Pair value{start+i,start+32+i};
        if(available(value.event)&&available(value.visual))return value;
    }
    return {};
}
}
