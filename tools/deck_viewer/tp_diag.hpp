#pragma once
// TRIAL DIAGNOSTIC (removed before the commit): what a teleport leaves behind, value by value. SKATE3_TP_DIAG=1.
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>
namespace tp_diag {
inline bool on(){static const bool v=[]{char* e=nullptr;std::size_t n=0;const bool r=_dupenv_s(&e,&n,"SKATE3_TP_DIAG")==0&&e&&*e=='1';std::free(e);return r;}();return v;}
inline unsigned mask(){static const unsigned v=[]{char* e=nullptr;std::size_t n=0;unsigned r=~0u;if(_dupenv_s(&e,&n,"SKATE3_TP_WIPE")==0&&e&&*e)r=static_cast<unsigned>(std::strtoul(e,nullptr,0));std::free(e);return r;}();return v;}
inline unsigned shown=99; // ticks reported since the last marked teleport
inline bool env(const char* name){char* e=nullptr;std::size_t n=0;const bool r=_dupenv_s(&e,&n,name)==0&&e&&*e=='1';std::free(e);return r;} // SKATE3_TP_LONG, SKATE3_TP_SPOIL
template<class T> void field(unsigned k,const char* name,const T& v){
    if constexpr(std::is_trivially_copyable_v<T>&&!std::is_pointer_v<T>){
        std::uint64_t h=1469598103934665603ull;const auto* p=reinterpret_cast<const unsigned char*>(std::addressof(v));
        for(std::size_t i=0;i<sizeof(T);++i){h^=p[i];h*=1099511628211ull;}
        std::printf("TPD %u %s %016llx",k,name,static_cast<unsigned long long>(h));
        for(std::size_t i=0;i+4<=sizeof(T)&&i<1024;i+=4){std::uint32_t w;std::memcpy(&w,p+i,4);std::printf(" %x",w);}
        if constexpr(sizeof(T)<4)std::printf(" b%x",static_cast<unsigned>(p[0]));
        std::printf("\n");
    }else std::printf("TPD %u %s ?\n",k,name);
}
}
#define TPD(k,x) tp_diag::field(k,#x,x)
