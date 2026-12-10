#pragma once
#include <string>
#include <cstdint>
#include <cstdio>
#include <sys/types.h>
#include <sys/socket.h>

// Helper.h should contain the structs, functions, constants, etc. that are used more than one time in the project. For example, the structs that are used in both server and client, the constants that are used in all three files.

struct FuncEntry
{
    std::string funcName;
    int64_t byteOffsetInResolveBin; // where this function's FUNC header record sits
};

struct PendingPatch
{
    int64_t byteOffsetOfOffsetField; // where in resolve.bin to seek back and overwrite
    std::string targetFuncName;
};


const int MAX_VARS_PER_FRAME = 16;
const int MAX_STACK_DEPTH = 64;
const int IO_BUFFER_SIZE=64*1024;
const int CHECKSUM_SIZE=4;
const uint8_t STATUS_OK=0;
const uint8_t STATUS_ERROR=1;


// ---- Structs (same as Phase 1, so the file can be read back exactly as it was written) ----
struct Variable
{
    std::string name;
    int32_t value;
};


struct Frame
{
    std::string func_name;
    int32_t argc;
    Variable argv[MAX_VARS_PER_FRAME];
    int32_t returnLine;
    Variable locals[MAX_VARS_PER_FRAME];
    int32_t localCount;
};


struct Snapshot
{
    Frame callStack[MAX_STACK_DEPTH];
    int32_t stackDepth;
};



struct TTDBHeader
{
    char magic[4]; // "TTDB"
    int32_t version;
    int32_t stepCount;
    int64_t indexOffset;
};

//checksum

uint32_t checksum_upd(uint32_t sum, const char* buf,size_t n)
{
    for(size_t i=0;i<n;i++)
    {
      unsigned char a=buf[i];
      sum=sum*31+a;
    }
    return sum;
}
//sendAll


bool sendAll(int sock, const char *buf, size_t n)
{
    size_t s=0;
    while(s<n)
    {
        ssize_t connection=send(sock,buf+s,n-s,MSG_NOSIGNAL);
        if(connection<=0)
        {
            return false;
        }
        s=s+connection;
    }
    return true;
    // send() can send fewer bytes than asked for, so keep calling it until all n bytes are sent.
    // Use the flag MSG_NOSIGNAL. Return false if the connection fails.
}

bool recvAll(int sock, char *buf, size_t n)
{
    size_t r=0;
    while(r<n)
    {
        ssize_t connection=recv(sock,buf+r,n-r,0);
        if(connection<=0)
        {
            return false;
        }
        r=r+connection;
    }
    return true;
}

bool sendMessage(int sock, uint8_t stat, const char* data, size_t n)
{
    char st=stat;
    uint32_t s=checksum_upd(0,&st,1);
    s=checksum_upd(s,data,n);
    char *sumBytes=(char*)&s;

    if(!sendAll(sock,&st,1))
    {
        return false;
    }
    if(!sendAll(sock,data,n))
    {
        return false;
    }
    if(!sendAll(sock,sumBytes,CHECKSUM_SIZE))
    {
        return false;
    }
    
    shutdown(sock, SHUT_WR);
    return true;
}

bool send_file(int sock, uint8_t stat, const char* path)
{
    FILE *fl=fopen(path,"rb");
    if(!fl)
    {
        return false;
    }
    char st=stat;
    uint32_t s=checksum_upd(0,&st,1);
    if(!sendAll(sock,&st,1))
    {
        fclose(fl);
        return false;
    }
    char buf[IO_BUFFER_SIZE];
    size_t n;
    while((n=fread(buf,1,IO_BUFFER_SIZE,fl))>0)
    {
        s=checksum_upd(s,buf,n);
        if(!sendAll(sock,buf,n))
        {
            fclose(fl);
            return false;
        }
    }
    fclose(fl);
    char *sumBytes=(char*)&s;
    if(!sendAll(sock,sumBytes,CHECKSUM_SIZE))
    {
        return false;
    }
    shutdown(sock, SHUT_WR);
    return true;
}


struct TrailerChecker
{
    uint32_t sum;
    char held[CHECKSUM_SIZE];
    int heldCount;


    TrailerChecker()
    {
        sum=0;
        heldCount=0;
    }


    size_t feed(const char* in, size_t n, char* out)
    {
        size_t total=0;
        for(int i=0;i<heldCount;i++)
        {
            out[total]=held[i];
            total++;
        }
        for(size_t i=0;i<n;i++)
        {
            out[total]=in[i];
            total++;
        }
        if(total<=CHECKSUM_SIZE)
        {
            for(size_t i=0;i<total;i++)
            {
                held[i]=out[i];
            }
            heldCount=total;
            return 0;
        }
        size_t release=total-CHECKSUM_SIZE;

        for(int i=0;i<CHECKSUM_SIZE;i++)
        {
            held[i]=out[release+i];
        }
        heldCount=CHECKSUM_SIZE;
        sum=checksum_upd(sum,out,release);
        return release;
    }


    bool verify()
    {
        if(heldCount!=CHECKSUM_SIZE)
        {
            return false;
        }
        char *sumBytes=(char*)&sum;
        for(int i=0;i<CHECKSUM_SIZE;i++)
        {
            if(sumBytes[i]!=held[i])
            {
                return false;
            }
        }
        return true;
    }

    const char* trailer()
    {
        return held;
    }
};