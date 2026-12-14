#include "../../linux/platform/safe_replace.h"
#include <cassert>
#include <map>
#include <string>
#include <stdio.h>
using std::string;
// Emulates fsdev's no-overwrite rename semantics and failures in any operation.
struct Mock {
    std::map<string,int> files;
    unsigned op, faults;
    Mock() : op(0), faults(0) {}
    bool fault() {
        bool fail = (faults >> op++) & 1;
        if (fail) errno = EIO;
        return fail;
    }
    int state(const string &name) {
        if (fault()) return -1;
        return files.count(name) ? (files[name] == 0 ? 1 : 2) : 0;
    }
    bool move(const string &src,const string &dst) {
        if (fault() || files.count(dst) || !files.count(src)) return false;
        files[dst] = files[src]; files.erase(src); return true;
    }
    bool erase(const string &path) {
        if (fault()) return false;
        return files.erase(path) == 1;
    }
};
int main() {
    using namespace SierraFiles;
    unsigned checks = 0;
    const string src="1.b.tmp", dst="1.b", pending=dst+".pending", bak=dst+".bak";
    for (unsigned variant=0; variant<4; ++variant) {
        for (unsigned mask=0; mask<4096; ++mask) {
            Mock m;
            m.files[src]=3; m.files[bak]=1;
            if (variant==1) m.files[pending]=2;
            if (variant==2) m.files[pending]=1;
            if (variant==0 || variant==2) m.files[dst]=2;
            m.faults=mask;
            bool ok=install(m,src,dst,true);
            m.op=m.faults=0;
            assert(recover(m,dst));
            assert(recover(m,dst));
            assert(!m.files.count(pending));
            if (ok) {
                assert(m.files[dst]==3 && !m.files.count(src));
                assert(m.files[bak]==(variant==3?1:2));
            } else {
                if (variant==3) assert(!m.files.count(dst));
                else assert(m.files[dst]==2);
            }
            // Once explicitly deleted, a backup does not restore a slot.
            m.files.erase(dst); assert(recover(m,dst)); assert(!m.files.count(dst));
            ++checks;
        }
    }
    Mock m;
    m.files[dst]=2;
    assert(!install(m,src,dst,true));
    m.files[src]=0;
    assert(!install(m,src,dst,true));
    m.files[src]=3;
    assert(!install(m,src,dst,false) && m.files[dst]==2);
    assert(!install(m,dst,dst,true));
    puts("Empty, missing, existing and alias checks passed");
    printf("%u fault combinations passed\n", checks);
}
