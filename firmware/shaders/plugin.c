// The shader compiler of the virtual GPU, as iOS's compiler service loads it next to Apple's Metal driver (gpudriver.py). A virtual GPU compiles nothing: it takes the shader as the
// app brought it, in a library file (metallib) of its own, and the computer's GPU driver does the rest. Every call that does work here is one of the service's own.
#include <stddef.h>
#include <stdint.h>
extern void *malloc(size_t); extern void free(void *); extern void *memcpy(void *, const void *, size_t);
typedef struct Module Module; typedef struct Shared Shared; typedef struct Value Value; typedef struct Buffer Buffer; typedef struct Lib Lib;
extern unsigned LLVMGetNamedMetadataNumOperands(Module *, const char *), LLVMGetMDNodeNumOperands(Value *); extern void LLVMGetNamedMetadataOperands(Module *, const char *, Value **), LLVMGetMDNodeOperands(Value *, Value **);
extern const char *LLVMGetTarget(Module *), *LLVMGetValueName2(Value *, size_t *), *LLVMGetBufferStart(Buffer *); extern size_t LLVMGetBufferSize(Buffer *); extern void LLVMDisposeMemoryBuffer(Buffer *);
extern Shared *LLVMExtraMakeSharedModule(Module *); extern void LLVMExtraDisposeSharedModule(Shared *);
extern void *MTLGPUCompilerCreate(int); extern void MTLGPUCompilerDestroy(void *); extern int MTLDowngradeAIRModule(Module *, uint64_t target, int); extern void *MTLMetalFunctionCreate(Shared *, const char *name); extern Lib *MTLMetalLibCreateExecutableWithTriple(const char *name, const char *triple); extern void MTLMetalLibInsertFunction(Lib *, void *); extern Buffer *MTLWriteMetalLibToMemoryBuffer(Lib *);
typedef struct { Buffer *reply; void *gpu; uint64_t target; } Compiler;    // gpu: not used, but making it readies the service's library
#define API __attribute__((visibility("default")))

static Value *entry(Module *m, const char *kind) {                              // the function that "air.vertex" and the like name first
    const unsigned n = LLVMGetNamedMetadataNumOperands(m, kind); if (!n) return 0;
    Value **l = malloc(n * sizeof *l); LLVMGetNamedMetadataOperands(m, kind, l); Value *node = l[0]; free(l);
    const unsigned k = node ? LLVMGetMDNodeNumOperands(node) : 0; if (!k) return 0;
    l = malloc(k * sizeof *l); LLVMGetMDNodeOperands(node, l); Value *f = l[0]; free(l); return f; }

API Compiler *MTLCompilerCreate(const uint64_t *target, size_t size) { if (size != 8) return 0; Compiler *c = malloc(sizeof *c); c->reply = 0; c->target = *target; c->gpu = MTLGPUCompilerCreate(1); return c; }
API void MTLCompilerReleaseReply(Compiler *c) { if (c && c->reply) { LLVMDisposeMemoryBuffer(c->reply); c->reply = 0; } }
API void MTLCompilerDelete(Compiler *c) { if (c) { MTLCompilerReleaseReply(c); if (c->gpu) MTLGPUCompilerDestroy(c->gpu); free(c); } }
API int MTLCompilerBuildRequestWithOptions(Compiler *c, const void *options, size_t optionsSize, unsigned flags, Module *m, const void **out, size_t *outSize, const void **reflection, size_t *reflectionSize, const void **stats, size_t *statsSize, const char **error) {
    c->reply = 0; if (!m) { *error = "no shader"; return 1; }
    if (!MTLDowngradeAIRModule(m, c->target, 0)) { *error = 0; return 0; }
    Value *f = entry(m, "air.vertex"); if (!f) f = entry(m, "air.fragment"); if (!f) f = entry(m, "air.kernel");
    size_t n = 0; const char *s = f ? LLVMGetValueName2(f, &n) : 0; char *name = malloc(n + 1); if (s) memcpy(name, s, n); else n = 0; name[n] = 0; const char *target = LLVMGetTarget(m);
    Shared *shared = LLVMExtraMakeSharedModule(m); Lib *lib = MTLMetalLibCreateExecutableWithTriple(name, target);
    if (lib) { MTLMetalLibInsertFunction(lib, MTLMetalFunctionCreate(shared, name)); c->reply = MTLWriteMetalLibToMemoryBuffer(lib); }
    LLVMExtraDisposeSharedModule(shared); free(name); if (!c->reply) { *error = "the shader library cannot be written"; return 1; }
    *out = LLVMGetBufferStart(c->reply); *outSize = LLVMGetBufferSize(c->reply); *reflection = 0; *reflectionSize = 0; *stats = 0; *statsSize = 0; *error = 0; return 0; }
