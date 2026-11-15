#pragma once
#include <string>
#include<vector>
#include <cstdint>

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
        return true;
    }
    // send() can send fewer bytes than asked for, so keep calling it until all n bytes are sent.
    // Use the flag MSG_NOSIGNAL. Return false if the connection fails.
}

bool sendMessage(int sock, uint8_t stat, const char* data, size_t n)
{
    std::vector <char> txt;
    txt.push_back(stat);
    for(size_t i=0;i<n;i++)
    {
        txt.push_back(data[i]);
    }
    uint32_t s=checksum_upd(0,txt.data(),txt.size());
    char *sumBytes=(char*)&s;
    for(int i=0;i<4;i++)
    {
        txt.push_back(sumBytes[i]);
    }
    if(!sendAll(sock,txt.data(),txt.size()))
    {
        return false;
    }
    shutdown(sock, SHUT_WR);
    return true;
}