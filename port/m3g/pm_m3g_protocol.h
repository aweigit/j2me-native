#ifndef PM_M3G_PROTOCOL_H
#define PM_M3G_PROTOCOL_H
#include <stdint.h>
#include <stddef.h>
#include <sys/socket.h>
#include <errno.h>
#define PM_M3G_MAGIC 0x3347504dU
#define PM_M3G_LIMIT (16*1024*1024U)
#define PM_M3G_ARGS 16
/* Fixed-width wire data, independent of ARM32/AArch64 pointer size. */
typedef struct {uint64_t scalar;int32_t count;uint32_t size,offset,reserved;} PM3GArg;
typedef struct {uint32_t magic,opcode,bytes,reserved;uint64_t result;char error[128];PM3GArg args[PM_M3G_ARGS];} PM3GPacket;
static inline int pm3g_io(int fd,void* buffer,size_t bytes,int send_it){char* p=(char*)buffer;while(bytes){ssize_t n=send_it?send(fd,p,bytes,MSG_NOSIGNAL):recv(fd,p,bytes,0);if(n<0&&errno==EINTR)continue;if(n<=0)return 0;p+=n;bytes-=n;}return 1;}
#endif
