#include "depth_diff.hpp"
#include <cassert>
int main(){
    DepthDiff d;
    d.add(0,0,0x1111,0x11ff);
    assert(!d.peak);
    d.add(1,0x100,0x400,0x1ff);
    d.add(2,0,0,0xffffff00u);
    d.add(3,0,0x800,0x300);
    assert(d.referenceOnly==1 && d.translatedOnly==1 && d.both==1);
    assert(d.index==2 && d.peak==0xffffff && d.sharedPeak==5);
}
