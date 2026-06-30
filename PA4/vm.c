#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#include "vm_dbg.h"

#define NOPS (16)

#define OPC(i) ((i)>>12)
#define DR(i) (((i)>>9)&0x7)
#define SR1(i) (((i)>>6)&0x7)
#define SR2(i) ((i)&0x7)
#define FIMM(i) ((i>>5)&01)
#define IMM(i) ((i)&0x1F)
#define SEXTIMM(i) sext(IMM(i),5)
#define FCND(i) (((i)>>9)&0x7)
#define POFF(i) sext((i)&0x3F, 6)
#define POFF9(i) sext((i)&0x1FF, 9)
#define POFF11(i) sext((i)&0x7FF, 11)
#define FL(i) (((i)>>11)&1)
#define BR(i) (((i)>>6)&0x7)
#define TRP(i) ((i)&0xFF)   

//New OS declarations
//  OS Bookkeeping constants 
#define OS_MEM_SIZE 4096    // OS Region size. At the same time, constant free-list starting header 

#define Cur_Proc_ID 0       // id of the current process
#define Proc_Count 1        // total number of processes, including ones that finished executing.
#define OS_STATUS 2         // Bit 0 shows whether the PCB list is full or not

//  Process list and PCB related constants
#define PCB_SIZE 6  // Number of fields in a PCB

#define PID_PCB 0   // holds the pid for a process
#define PC_PCB 1    // value of the program counter for the process
#define BSC_PCB 2   // base value of code section for the process
#define BDC_PCB 3   // bound value of code section for the process
#define BSH_PCB 4   // value of heap section for the process
#define BDH_PCB 5   // holds the bound value of heap section for the process

#define CODE_SIZE 4096
#define HEAP_INIT_SIZE 4096
//New OS declarations


bool running = true;

typedef void (*op_ex_f)(uint16_t i);
typedef void (*trp_ex_f)();

enum { trp_offset = 0x20 };
enum regist { R0 = 0, R1, R2, R3, R4, R5, R6, R7, RPC, RCND, RBSC, RBDC, RBSH, RBDH, RCNT };
enum flags { FP = 1 << 0, FZ = 1 << 1, FN = 1 << 2 };

uint16_t mem[UINT16_MAX] = {0};
uint16_t reg[RCNT] = {0};
uint16_t PC_START = 0x3000;

void initOS();
int createProc(char *fname, char* hname);
void loadProc(uint16_t pid);
static inline void tyld();
uint16_t allocMem(uint16_t size);
int freeMem(uint16_t ptr);
static inline uint16_t mr(uint16_t address);
static inline void mw(uint16_t address, uint16_t val);
static inline void tbrk();
static inline void thalt();
static inline void trap(uint16_t i);

static inline uint16_t sext(uint16_t n, int b) { return ((n>>(b-1))&1) ? (n|(0xFFFF << b)) : n; }
static inline void uf(enum regist r) {
    if (reg[r]==0) reg[RCND] = FZ;
    else if (reg[r]>>15) reg[RCND] = FN;
    else reg[RCND] = FP;
}
static inline void add(uint16_t i)  { reg[DR(i)] = reg[SR1(i)] + (FIMM(i) ? SEXTIMM(i) : reg[SR2(i)]); uf(DR(i)); }
static inline void and(uint16_t i)  { reg[DR(i)] = reg[SR1(i)] & (FIMM(i) ? SEXTIMM(i) : reg[SR2(i)]); uf(DR(i)); }
static inline void ldi(uint16_t i)  { reg[DR(i)] = mr(mr(reg[RPC]+POFF9(i))); uf(DR(i)); }
static inline void not(uint16_t i)  { reg[DR(i)]=~reg[SR1(i)]; uf(DR(i)); }
static inline void br(uint16_t i)   { if (reg[RCND] & FCND(i)) { reg[RPC] += POFF9(i); } }
static inline void jsr(uint16_t i)  { reg[R7] = reg[RPC]; reg[RPC] = (FL(i)) ? reg[RPC] + POFF11(i) : reg[BR(i)]; }
static inline void jmp(uint16_t i)  { reg[RPC] = reg[BR(i)]; }
static inline void ld(uint16_t i)   { reg[DR(i)] = mr(reg[RPC] + POFF9(i)); uf(DR(i)); }
static inline void ldr(uint16_t i)  { reg[DR(i)] = mr(reg[SR1(i)] + POFF(i)); uf(DR(i)); }
static inline void lea(uint16_t i)  { reg[DR(i)] =reg[RPC] + POFF9(i); uf(DR(i)); }
static inline void st(uint16_t i)   { mw(reg[RPC] + POFF9(i), reg[DR(i)]); }
static inline void sti(uint16_t i)  { mw(mr(reg[RPC] + POFF9(i)), reg[DR(i)]); }
static inline void str(uint16_t i)  { mw(reg[SR1(i)] + POFF(i), reg[DR(i)]); }
static inline void rti(uint16_t i) {} // unused
static inline void res(uint16_t i) {} // unused
static inline void tgetc() { reg[R0] = getchar(); }
static inline void tout() { fprintf(stdout, "%c", (char)reg[R0]); }
static inline void tputs() {
    uint16_t *p = mem + reg[R0];
    while(*p) {
        fprintf(stdout, "%c", (char)*p);
        p++;
    }
}
static inline void tin() { reg[R0] = getchar(); fprintf(stdout, "%c", reg[R0]); }
static inline void tputsp() { /* Not Implemented */ }

static inline void tinu16() { fscanf(stdin, "%hu", &reg[R0]); }
static inline void toutu16() { fprintf(stdout, "%hu\n", reg[R0]); }


trp_ex_f trp_ex[10] = { tgetc, tout, tputs, tin, tputsp, thalt, tinu16, toutu16, tyld, tbrk };
static inline void trap(uint16_t i) { trp_ex[TRP(i)-trp_offset](); }
op_ex_f op_ex[NOPS] = { /*0*/ br, add, ld, st, jsr, and, ldr, str, rti, not, ldi, sti, jmp, res, lea, trap };

void ld_img(char *fname, uint16_t offset, uint16_t size) {
    FILE *in = fopen(fname, "rb");
    if (NULL==in) {
        fprintf(stderr, "Cannot open file %s.\n", fname);
        exit(1);    
    }
    uint16_t *p = mem + offset;
    fread(p, sizeof(uint16_t), (size), in);
    fclose(in);
}

void run(char* code, char* heap) {

    while(running) {
        uint16_t i = mr(reg[RPC]++);
        op_ex[OPC(i)](i);
    }
}


// YOUR CODE STARTS HERE

void initOS() {
    mem[Cur_Proc_ID] = 0xFFFF;
    mem[Proc_Count] = 0;
    mem[OS_STATUS] = 0x0000;
    // Initialize the free list
    mem[OS_MEM_SIZE] = (UINT16_MAX - OS_MEM_SIZE - 1);  // Size of the free chunk
    mem[4097] = 0;  // Next pointer (null terminator for the list)
}


uint16_t allocMem(uint16_t size) {
    uint16_t curr = OS_MEM_SIZE; 
    uint16_t prev = 0;

    while (curr != 0) {
        uint16_t chunk_size = mem[curr];
        uint16_t next = mem[curr + 1];

        if (chunk_size >= size + 2) {
            uint16_t alloc = curr + chunk_size - size;
            mem[alloc] = size;
            mem[alloc + 1] = 42;
            mem[curr] = chunk_size - size - 2;
            return alloc + 2;
        }
        prev = curr;
        curr = next;
    }
    return 0; 
}

int freeMem(uint16_t ptr) {
    if (ptr < OS_MEM_SIZE) return 0; 

    uint16_t hdr = ptr - 2;
    if (mem[hdr + 1] != 42) return 0; 

    uint16_t size = mem[hdr];
    mem[hdr + 1] = mem[OS_MEM_SIZE + 1]; 
    mem[OS_MEM_SIZE + 1] = hdr; 
    mem[hdr + 1] = 0;

    return 1;
}



// process functions to implement
int createProc(char *fname, char* hname) {
    uint16_t base_code = allocMem(CODE_SIZE);
    if (base_code == 0) {
        fprintf(stderr, "Cannot create code segment.\n");
        return 0;
    }
    uint16_t base_heap = allocMem(HEAP_INIT_SIZE);
    if (base_heap == 0) {
        fprintf(stderr, "Cannot create heap segment.\n");
        freeMem(base_code);
        return 0;
    }
    uint16_t base_pcb = 12 + mem[Proc_Count] * PCB_SIZE;
    if (base_pcb + PCB_SIZE >= OS_MEM_SIZE) {
        fprintf(stderr, "The OS memory region is full. Cannot create a new PCB.\n");
        freeMem(base_code);
        freeMem(base_heap);
        return 0;
    }
    ld_img(fname, base_code, CODE_SIZE);
    ld_img(hname, base_heap, HEAP_INIT_SIZE);

    mem[base_pcb + PID_PCB] = mem[Proc_Count];
    mem[base_pcb + PC_PCB] = 0x3000;
    mem[base_pcb + BSC_PCB] = base_code;
    mem[base_pcb + BDC_PCB] = CODE_SIZE;
    mem[base_pcb + BSH_PCB] = base_heap;
    mem[base_pcb + BDH_PCB] = HEAP_INIT_SIZE;

    mem[Proc_Count]++;
    return 1;
}


void loadProc(uint16_t pid) {
    uint16_t base_pcb = 12 + (pid * PCB_SIZE);
    reg[Cur_Proc_ID] = mem[base_pcb + PID_PCB];
    reg[RPC] = mem[base_pcb + PC_PCB];
    reg[RBSC] = mem[base_pcb + BSC_PCB];
    reg[RBDC] = mem[base_pcb + BDC_PCB];
    reg[RBSH] = mem[base_pcb + BSH_PCB];
    reg[RBDH] = mem[base_pcb + BDH_PCB];
}



// instructions to implement
static inline void tbrk() {
    
}

static inline void tyld() {

}


// instructions to modify
static inline void thalt() {
    running = false; 
} 

static inline uint16_t mr(uint16_t address) {

    
    uint16_t offset = address & 0x0FFF; 
    uint16_t bound,base;

    if ((address & 0xF000) == 0x3000) {
        base = reg[RBSC];
        bound = reg[RBDC];
        if (offset >= bound) {

            fprintf(stderr, "Segmentation Fault Inside Code Segment.\n");
            exit(1);

        }
    } else if ((address & 0xF000) == 0x4000) {

        base = reg[RBSH];
        bound = reg[RBDH];

        if (offset >= bound) {

            fprintf(stderr, "Segmentation Fault Inside Heap Segment.\n");
            exit(1);

        }
    } else {

        fprintf(stderr, "Segmentation Fault.\n");
        exit(1);

    }

    return mem[base + offset];
}

static inline void mw(uint16_t address, uint16_t val) {

    uint16_t base, bound;
    uint16_t offset = address & 0x0FFF; 

    if ((address & 0xF000) == 0x3000) {

        base = reg[RBSC];
        bound = reg[RBDC];

        if (offset >= bound) {
            fprintf(stderr, "Segmentation Fault Inside Code Segment.\n");
            exit(1);

        }

    } else if ((address & 0xF000) == 0x4000) {
        base = reg[RBSH];
        bound = reg[RBDH];

        if (offset >= bound) {
            fprintf(stderr, "Segmentation Fault Inside Heap Segment.\n");
            exit(1);

        }
    } else {

        fprintf(stderr, "Segmentation Fault.\n");
        exit(1);
        
    }

    mem[base + offset] = val;
}




// YOUR CODE ENDS HERE