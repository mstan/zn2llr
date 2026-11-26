#include "zn2/inputs.h"
#include <cstdio>
int main(int argc,char** argv) {
    if (argc!=6) return 2;
    const auto& f=zn2_input_frontend;
    if (!f.configure(argv[1],argv[2])) {std::fprintf(stderr,"%s\n",f.error());return 3;}
    const char* ids[]={"bios","game","qsound"};
    for (int i=0;i<3;++i) if (!f.set_input(ids[i],argv[i+3])) {
        std::fprintf(stderr,"%s\n",f.error());return 4;
    }
    if (!f.prepare()) {std::fprintf(stderr,"%s\n",f.error());return 5;}
    std::puts(zn2_inputs_region_root());return 0;
}
