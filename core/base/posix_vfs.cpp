#include "core/base/posix_vfs.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <cstring>
#include <algorithm>
#include <limits>

namespace kritika {
namespace {
constexpr std::size_t max_path=1024;
constexpr std::size_t max_component=255;
bool valid_component(std::string_view x) noexcept {
    return !x.empty()&&x.size()<=max_component&&x!="."&&x!=".."&&
        x.find('\0')==std::string_view::npos&&x.find('\\')==std::string_view::npos;
}
Error map_open_errno(int error) noexcept {
    return error==ENOENT||error==ENOTDIR?Error::not_found:
           error==ELOOP?Error::invalid_argument:Error::io_error;
}
}
PosixReadOnlyVfs::PosixReadOnlyVfs(std::string_view root) noexcept {
    if(root.empty()||root.size()>max_path||root.find('\0')!=std::string_view::npos) return;
    char name[max_path+1]{};
    std::memcpy(name,root.data(),root.size());
    root_=::open(name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
}
PosixReadOnlyVfs::~PosixReadOnlyVfs() {
    for(auto& s:slots_) if(s.fd>=0) (void)::close(s.fd);
    if(root_>=0)(void)::close(root_);
}
PosixReadOnlyVfs::Slot* PosixReadOnlyVfs::lookup(FileHandle file) noexcept {
    const auto index=file.value&255u;const auto gen=file.value>>8u;
    if(index==0||index>slots_.size()) return nullptr;
    auto& s=slots_[static_cast<std::size_t>(index-1)];
    return s.fd>=0&&s.generation==gen?&s:nullptr;
}
Result<FileHandle> PosixReadOnlyVfs::open(std::string_view path) noexcept {
    if(root_<0) return {{},Error::unavailable};
    if(path.empty()||path.size()>max_path||path.front()=='/'||path.back()=='/') return {{},Error::invalid_argument};
    // Validate the entire relative name before opening anything.
    std::size_t from=0;
    while(from<path.size()) {
        const auto end=path.find('/',from);
        const auto n=end==std::string_view::npos?path.size()-from:end-from;
        if(!valid_component(path.substr(from,n))) return {{},Error::invalid_argument};
        if(end==std::string_view::npos)break;
        from=end+1;
    }
    std::size_t index=0;
    for(;index<slots_.size();++index) if(slots_[index].fd<0&&slots_[index].generation<max_generation)break;
    if(index==slots_.size()) return {{},Error::insufficient_capacity};
    int current=root_;
    from=0;
    while(from<path.size()) {
        const auto end=path.find('/',from);
        const auto n=end==std::string_view::npos?path.size()-from:end-from;
        char name[max_component+1]{};std::memcpy(name,path.data()+from,n);
        const bool last=end==std::string_view::npos;
        const int fd=::openat(current,name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK|(last?0:O_DIRECTORY));
        const int open_error=errno;
        if(current!=root_)(void)::close(current);
        if(fd<0)return {{},map_open_errno(open_error)};
        if(last) {
            struct stat st{};
            if(::fstat(fd,&st)!=0||!S_ISREG(st.st_mode)) {(void)::close(fd);return {{},Error::invalid_argument};}
            auto& s=slots_[index];s.fd=fd;++s.generation;
            return {FileHandle{(s.generation<<8u)|(static_cast<u64>(index)+1u)},Error::ok};
        }
        current=fd;
        from=end+1;
    }
    return {{},Error::invalid_argument};
}
Result<u64> PosixReadOnlyVfs::size(FileHandle file) noexcept {
    auto* s=lookup(file);if(!s)return {0,Error::invalid_handle};
    struct stat st{};if(::fstat(s->fd,&st)!=0||st.st_size<0)return {0,Error::io_error};
    return {static_cast<u64>(st.st_size),Error::ok};
}
ReadResult PosixReadOnlyVfs::read_at(FileHandle file,u64 offset,std::span<std::byte> destination) noexcept {
    auto* s=lookup(file);if(!s)return {0,Error::invalid_handle};
    if(offset>static_cast<u64>(std::numeric_limits<off_t>::max()))return {0,Error::invalid_argument};
    if(destination.empty())return {};
    const auto size=std::min(destination.size(),static_cast<std::size_t>(std::numeric_limits<ssize_t>::max()));
    const auto n=::pread(s->fd,destination.data(),size,static_cast<off_t>(offset));
    if(n>=0)return {static_cast<std::size_t>(n),Error::ok};
    if(errno==EINTR||errno==EAGAIN||errno==EWOULDBLOCK)return {0,Error::would_block};
    return {0,Error::io_error};
}
Status PosixReadOnlyVfs::close(FileHandle file) noexcept {
    auto* s=lookup(file);if(!s)return {Error::invalid_handle};
    const int fd=s->fd;s->fd=-1;
    return {::close(fd)==0?Error::ok:Error::io_error};
}
} // namespace kritika
