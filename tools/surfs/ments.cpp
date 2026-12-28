// ments: the blocks of the part of the shared region that the GPU sees, how much of them is empty, and what is free. Reads only.
#include <unistd.h>
#include "../../src/gpu.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <filesystem>
#include <map>
#include <set>
#include <cstdio>
static u64 gpu_size(int c) { return (((8ull + c % 8) << (12 + c / 8)) + 16383) & ~16383ull; }
int main(){ std::string f; auto t=std::filesystem::file_time_type::min(); for(auto&d:std::filesystem::directory_iterator("/dev/shm")) if(d.path().filename().string().rfind("iosrun-",0)==0&&d.last_write_time()>t) f=d.path(),t=d.last_write_time();
 int fd=open(f.c_str(),O_RDONLY); if(mmap((void*)kShared,kSharedSize,PROT_READ,MAP_SHARED|MAP_FIXED_NOREPLACE|MAP_NORESERVE,fd,0)==MAP_FAILED) return 1;
 std::set<u64> fr; u64 fz=0; for(auto&[a,z]:*SH->gpufree) fz+=z,printf("%lu ",z>>20); printf("MB free in pieces, %lu MB; from %lu MB\n",fz>>20,(kShared+kSharedSize-SH->end)>>20);
 struct S{u64 n,z,res,zero;}; std::map<std::pair<bool,u64>,S> m; u64 at=SH->end; S tot[2]{}; while(at<kShared+kSharedSize){ auto fi=SH->gpufree->find(at); bool free=fi!=SH->gpufree->end(); u64 z=free?fi->second:(u64)*(u32*)at<<14; S&s=m[{free,z}]; auto add=[&](S&s){}; u64 res=0,zero=0; for(u64 p=at&~4095ull;p<at+z;p+=4096){ if(lseek(fd,p-kShared,SEEK_DATA)!=(off_t)(p-kShared)) continue; res+=4096; const u64*q=(u64*)p; bool any=false; for(int i=0;i<512&&!any;i++) any=q[i]; if(!any) zero+=4096; } for(S*x:{&s,&tot[free]}) x->n++,x->z+=z,x->res+=res,x->zero+=zero; u64 nx=at+z; nx=(nx+16383)&~16383ull; at=nx; }
 for(int i=0;i<2;i++) printf("%s: %lu blocks %lu MB, resident %lu MB, zeros %lu MB\n",i?"free":"used",tot[i].n,tot[i].z>>20,tot[i].res>>20,tot[i].zero>>20);
 for(auto&[k,s]:m) if(s.zero>8<<20) printf("  %s %6lu KB x %lu: resident %lu MB, zeros %lu MB\n",k.first?"free":"used",k.second>>10,s.n,s.res>>20,s.zero>>20); }
