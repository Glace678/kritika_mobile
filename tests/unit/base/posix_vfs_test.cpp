#include "core/base/posix_vfs.hpp"
#include <cassert>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unistd.h>
using namespace kritika;
int main(){
    char name[]="/tmp/s1-vfs-XXXXXX";assert(::mkdtemp(name)!=nullptr);
    const auto root=std::filesystem::path(name);std::filesystem::create_directory(root/"inner");
    {std::ofstream file(root/"inner"/"test",std::ios::binary);file<<"abcde";}
    std::filesystem::create_symlink("/etc/passwd",root/"escape");
    std::filesystem::create_directory_symlink("/etc",root/"escape-dir");
    PosixReadOnlyVfs vfs(root.string());assert(vfs.ready());
    for(const auto bad:{"../x","/etc/passwd","inner/../escape","inner//test","inner/","escape","escape-dir/passwd","inner"}) assert(!vfs.open(bad));
    auto f=vfs.open("inner/test");assert(f&&vfs.size(f.value).value==5);
    std::array<std::byte,8> out{};auto read=vfs.read_at(f.value,2,out);
    assert(read&&read.bytes_read==3&&out[0]==std::byte{'c'}&&out[2]==std::byte{'e'});
    assert(vfs.read_at(f.value,6,out).bytes_read==0);
    assert(vfs.close(f.value));auto another=vfs.open("inner/test");assert(another&&another.value.value!=f.value.value);
    assert(!vfs.size(f.value));assert(!vfs.close(f.value));assert(vfs.close(another.value));
    std::array<FileHandle,64> handles{};
    for(auto& h:handles){auto r=vfs.open("inner/test");assert(r);h=r.value;}
    assert(vfs.open("inner/test").error==Error::insufficient_capacity);
    for(auto h:handles)assert(vfs.close(h));
    std::filesystem::remove_all(root);std::cout<<"S1_VFS_PASS\n";
}
