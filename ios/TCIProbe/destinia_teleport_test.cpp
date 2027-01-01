#include "destinia_teleport.h"
#include <algorithm>
#include <cassert>
#include <vector>

using namespace destinia_teleport;

int main() {
    static_assert(count == 15);
    const int maps[] = {61,62,63,64,65,5,16,10,21,31,41,28,16,51,48};
    const int areas[] = {0,0,0,0,0,1,1,2,1,1,1,2,2,1,2};
    const int costs[] = {0,0,0,0,0,500,1000,2500,5000,7500,10000,15000,25000,35000,50000};
    for (int i=0; i<count; ++i) {
        auto d = destinationAt(i);
        assert(d && d->area == areas[i] && d->map == maps[i]);
        assert(d->cost == costs[i] && d->entry == 1);
        assert(d->kind == (i<5 ? Kind::city : Kind::boss));
        State s{0,i == 0 ? 62 : 61,costs[i],true};
        assert(canTeleport(s,i) == Reason::ok);
        if (i<5) {
            assert(isSafeCity(0,maps[i]));
            s.map = maps[i];
            assert(canTeleport(s,i) == Reason::alreadyHere);
        } else {
            --s.gold;
            assert(canTeleport(s,i) == Reason::insufficientGold);
        }
    }
    assert(!isSafeCity(0,60) && !isSafeCity(0,66) && !isSafeCity(1,61));
    assert(!destinationAt(-1) && !destinationAt(15));
    assert(canTeleport({},15) == Reason::invalidIndex);
    assert(canTeleport({0,61,500,false},5) == Reason::unavailable);
    assert(canTeleport({1,61,500,true},5) == Reason::outsideCity);
    assert(formatCost(destinations[2]) == "GRATIS");
    assert(formatCost(destinations[5]) == "500 G");
    assert(formatCost(destinations[14]) == "50000 G");

    constexpr int width = 478, height = 240;
    constexpr size_t bytes = width*height*2;
    std::vector<uint8_t> frame(bytes+4,0xaa);
    Notice n;
    auto paint = [&] { return paintNotice(frame.data()+2,bytes,width,height,n); };
    assert(!paint());
    for (bool arrived : {false,true}) {
        std::fill(frame.begin(),frame.end(),0xaa);
        n.start(0,arrived);
        assert(n.frames == 90 && paint());
        const std::string msg = std::string(arrived ? "TELEPORTE: " : "FALHA: ")+destinations[0].name;
        int w = destinia_pixel::textWidth(msg.c_str())+9;
        int left = (width-w)/2;
        bool sawText = false;
        for (int y=0; y<height; ++y) {
            for (int x=0; x<width; ++x) {
                size_t p = 2+(y*width+x)*2;
                int pixel = frame[p] | (frame[p+1]<<8);
                bool inside = x>=left && x<left+w && y>=height-18 && y<height-3;
                assert((pixel != 0xaaaa) == inside);
                sawText |= pixel == (arrived ? 0xffff : 0xf986);
            }
        }
        assert(sawText && frame[0]==0xaa && frame[1]==0xaa);
        assert(frame[bytes+2]==0xaa && frame.back()==0xaa);
        for (int t=0; t<89; ++t) n.tick();
        assert(n.frames==1 && paint());
        n.tick();
        assert(!paint());
    }
    const auto before = frame;
    n.start(-1,true);
    assert(!paint());
    n.start(2,true);
    assert(!paintNotice(frame.data(),bytes-1,width,height,n));
    assert(!paintNotice(frame.data(),bytes,8,height,n));
    assert(!paintNotice(nullptr,bytes,width,height,n));
    assert(frame == before);
}
