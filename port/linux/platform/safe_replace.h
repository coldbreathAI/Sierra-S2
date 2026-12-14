#ifndef SIERRA_SAFE_REPLACE_H
#define SIERRA_SAFE_REPLACE_H
#include <errno.h>
#include <stdio.h>
#include <string>
#include <sys/stat.h>

// fsdev on SD can refuse rename onto an existing file. Only a .pending
// belongs to an unfinished replacement. Never resurrect a deleted .bak.
namespace SierraFiles {
struct Disk {
    int state(const std::string &name) {
        struct stat st;
        if (stat(name.c_str(), &st) == 0) {
            if (!S_ISREG(st.st_mode)) { errno = EISDIR; return -1; }
            return st.st_size > 0 ? 2 : 1;
        }
        return errno == ENOENT ? 0 : -1;
    }
    bool move(const std::string &src, const std::string &dst) {
        return rename(src.c_str(), dst.c_str()) == 0;
    }
    bool erase(const std::string &name) { return remove(name.c_str()) == 0; }
};

template <class FS>
bool archive(FS &fs, const std::string &dest) {
    const std::string bak = dest + ".bak";
    const int prior = fs.state(bak);
    if (prior < 0 || (prior && !fs.erase(bak))) return false;
    return fs.move(dest + ".pending", bak);
}

template <class FS>
bool recover(FS &fs, const std::string &dest) {
    const std::string pending = dest + ".pending";
    int p = fs.state(pending);
    if (p <= 0) return p == 0;
    int d = fs.state(dest);
    if (d < 0) return false;
    if (!d) return fs.move(pending, dest);
    if (d == 1) { errno = EIO; return false; }
    return archive(fs, dest);
}

template <class FS>
bool install(FS &fs, const std::string &source, const std::string &dest, bool replace) {
    if (source == dest || source == dest + ".pending" || source == dest + ".bak") {
        errno = EINVAL; return false;
    }
    const int src = fs.state(source);
    if (src != 2) { if (src >= 0) errno = src ? EIO : ENOENT; return false; }
    if (!recover(fs, dest)) return false;
    const int old = fs.state(dest);
    if (old < 0) return false;
    if (!old) return fs.move(source, dest);
    if (!replace) { errno = EEXIST; return false; }
    const std::string pending = dest + ".pending";
    if (!fs.move(dest, pending)) return false;
    if (!fs.move(source, dest)) {
        const int error = errno;
        fs.move(pending, dest);  // if still busy, startup retries this step
        errno = error;
        return false;
    }
    // A failure here leaves the previous version intact under .pending.
    // The verified new file is already installed. Retry cleanup at startup.
    archive(fs, dest);
    return true;
}
}
#endif
