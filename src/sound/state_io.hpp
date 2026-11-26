#pragma once
#include "pst_wire.h"
#include <array>
#include <stdexcept>
#include <type_traits>

namespace sonyzn2 {
/* Thin typed access to the engine's existing portable snapshot cursors. */
class SoundStateIo {
public:
    explicit SoundStateIo(PstW &writer) : w(&writer) {}
    explicit SoundStateIo(PstR &reader) : r(&reader) {}
    bool reading() const { return r != nullptr; }
    size_t remaining() const { return r ? size_t(r->end-r->p) : 0; }
    template<class... T> void operator()(T &...value) { (field(value), ...); }
private:
    PstW *w=nullptr;
    PstR *r=nullptr;
    static void require(int ok) {
        if (!ok) throw std::invalid_argument("Incomplete ZN sound state");
    }
    void field(bool &value) {
        uint8_t byte=value?1:0;
        if (w) require(pst_w_u8(w,byte));
        else {
            require(pst_r_u8(r,&byte));
            if (byte>1) throw std::invalid_argument("Invalid ZN sound flag");
            value=byte!=0;
        }
    }
    template<class T> void field(T &value) {
        static_assert(std::is_integral_v<T> || std::is_enum_v<T>);
        require(w ? pst_w_pod(w,&value,sizeof value,sizeof value)
                  : pst_r_pod(r,&value,sizeof value,sizeof value));
    }
    template<class T,size_t N> void field(T (&value)[N]) {
        for (auto &item:value) field(item);
    }
    template<class T,size_t N> void field(std::array<T,N> &value) {
        static_assert(std::is_integral_v<T> && !std::is_same_v<T,bool>);
        require(w ? pst_w_pod(w,value.data(),sizeof(T)*N,sizeof(T))
                  : pst_r_pod(r,value.data(),sizeof(T)*N,sizeof(T)));
    }
};
} // namespace sonyzn2
