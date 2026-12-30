// The shader compiler of the virtual GPU, as iOS's compiler service loads it next to Apple's Metal driver (gpudriver.py). A virtual GPU compiles nothing: it takes the shader as the
// app brought it, in a library file (metallib) of its own, and the computer's GPU driver does the rest. Every call that does work here is one of the service's own.
#include <stddef.h>
#include <stdint.h>
extern void *malloc(size_t); extern void free(void *); extern void *memcpy(void *, const void *, size_t);
typedef struct Module Module; typedef struct Shared Shared; typedef struct Value Value; typedef struct Buffer Buffer; typedef struct Lib Lib; typedef struct Context Context; typedef struct Type Type;
extern unsigned LLVMGetNamedMetadataNumOperands(Module *, const char *), LLVMGetMDNodeNumOperands(Value *); extern void LLVMGetNamedMetadataOperands(Module *, const char *, Value **), LLVMGetMDNodeOperands(Value *, Value **);
extern const char *LLVMGetTarget(Module *), *LLVMGetValueName2(Value *, size_t *), *LLVMGetBufferStart(Buffer *); extern size_t LLVMGetBufferSize(Buffer *); extern void LLVMDisposeMemoryBuffer(Buffer *);
extern Context *LLVMGetModuleContext(Module *); extern Type *LLVMInt32TypeInContext(Context *); extern Value *LLVMConstInt(Type *, unsigned long long, int), *LLVMMDNodeInContext(Context *, Value **, unsigned), *LLVMMDStringInContext(Context *, const char *, unsigned); extern Value *LLVMGetParam(Value *, unsigned); extern Type *LLVMTypeOf(Value *); extern unsigned LLVMGetPointerAddressSpace(Type *), LLVMCountParams(Value *); extern unsigned long long LLVMConstIntGetZExtValue(Value *); extern const char *LLVMGetMDString(Value *, unsigned *); extern void *LLVMValueAsMetadata(Value *); extern void *LLVMGetNamedMetadata(Module *, const char *, unsigned long); extern void clear(void *) __asm__("__ZN4llvm11NamedMDNode13clearOperandsEv"); extern void replace(void *node, unsigned, void *) __asm__("__ZN4llvm6MDNode18replaceOperandWithEjPNS_8MetadataE");      // iOS has no C name for it
extern Value *LLVMGetFirstFunction(Module *), *LLVMGetNextFunction(Value *), *LLVMGetNamedFunction(Module *, const char *); extern void LLVMSetValueName2(Value *, const char *, size_t), LLVMReplaceAllUsesWith(Value *, Value *);
extern Type *LLVMGlobalGetValueType(Value *), *LLVMGetReturnType(Type *), *LLVMGetElementType(Type *), *LLVMStructGetTypeAtIndex(Type *, unsigned); extern int LLVMGetTypeKind(Type *); extern unsigned LLVMGetVectorSize(Type *), LLVMGetIntTypeWidth(Type *), LLVMCountStructElementTypes(Type *);
typedef struct Builder Builder; typedef struct Block Block; extern Builder *LLVMCreateBuilderInContext(Context *); extern void LLVMPositionBuilderBefore(Builder *, Value *), LLVMDisposeBuilder(Builder *), LLVMSetOperand(Value *, unsigned, Value *); extern Type *LLVMFloatTypeInContext(Context *); extern Block *LLVMGetFirstBasicBlock(Value *), *LLVMGetNextBasicBlock(Block *);
extern Value *LLVMBuildExtractValue(Builder *, Value *, unsigned, const char *), *LLVMBuildInsertValue(Builder *, Value *, Value *, unsigned, const char *), *LLVMBuildExtractElement(Builder *, Value *, Value *, const char *), *LLVMBuildInsertElement(Builder *, Value *, Value *, Value *, const char *), *LLVMBuildFAdd(Builder *, Value *, Value *, const char *), *LLVMBuildFMul(Builder *, Value *, Value *, const char *), *LLVMConstReal(Type *, double), *LLVMGetBasicBlockTerminator(Block *), *LLVMIsAReturnInst(Value *), *LLVMGetOperand(Value *, unsigned); extern int LLVMGetNumOperands(Value *);
extern int memcmp(const void *, const void *, size_t); extern void LLVMAddNamedMetadataOperand(Module *, const char *, Value *);
extern Shared *LLVMExtraMakeSharedModule(Module *); extern void LLVMExtraDisposeSharedModule(Shared *);
extern void *MTLGPUCompilerCreate(int); extern void MTLGPUCompilerDestroy(void *); extern int MTLDowngradeAIRModule(Module *, uint64_t target, int); extern void *MTLMetalFunctionCreate(Shared *, const char *name); extern Lib *MTLMetalLibCreateExecutableWithTriple(const char *name, const char *triple); extern void MTLMetalLibInsertFunction(Lib *, void *); extern Buffer *MTLWriteMetalLibToMemoryBuffer(Lib *);
typedef struct { Buffer *reply; void *gpu; uint64_t target; } Compiler;    // gpu: not used, but making it readies the service's library
#define API __attribute__((visibility("default")))

static Value *entry(Module *m, const char *kind) {                              // the function that "air.vertex" and the like name first
    const unsigned n = LLVMGetNamedMetadataNumOperands(m, kind); if (!n) return 0;
    Value **l = malloc(n * sizeof *l); LLVMGetNamedMetadataOperands(m, kind, l); Value *node = l[0]; free(l);
    const unsigned k = node ? LLVMGetMDNodeNumOperands(node) : 0; if (!k) return 0;
    l = malloc(k * sizeof *l); LLVMGetMDNodeOperands(node, l); Value *f = l[0]; free(l); return f; }

static int says(Value *v, const char *t, unsigned n) { unsigned k = 0; const char *s = v ? LLVMGetMDString(v, &k) : 0; return s && k == n && !memcmp(s, t, n); }

// Shaders that OpenGL makes by itself do not say which version of Metal's shader format they are in, which the service takes for granted, and call their language "OpenGL ES GLSL".
static void versions(Module *m) {
    Context *c = LLVMGetModuleContext(m); Type *t = LLVMInt32TypeInContext(c); Value *v[4] = {LLVMMDStringInContext(c, "Metal", 5), LLVMConstInt(t, 2, 0), LLVMConstInt(t, 4, 0), LLVMConstInt(t, 0, 0)};
    if (!LLVMGetNamedMetadataNumOperands(m, "air.version")) LLVMAddNamedMetadataOperand(m, "air.version", LLVMMDNodeInContext(c, v + 1, 3));
    Value *w[16]; const unsigned k = LLVMGetNamedMetadataNumOperands(m, "air.compile_options"); if (k && k <= 16) { LLVMGetNamedMetadataOperands(m, "air.compile_options", w); clear(LLVMGetNamedMetadata(m, "air.compile_options", 19));       // one of its options Metal does not know
        for (unsigned i = 0; i < k; i++) { Value *o[4]; if (LLVMGetMDNodeNumOperands(w[i]) == 1 && (LLVMGetMDNodeOperands(w[i], o), says(o[0], "air.compile.native_double_disable", 33))) continue; LLVMAddNamedMetadataOperand(m, "air.compile_options", w[i]); } }
    if (!LLVMGetNamedMetadataNumOperands(m, "air.language_version")) LLVMAddNamedMetadataOperand(m, "air.language_version", LLVMMDNodeInContext(c, v, 4));
    else { Value *l[1 + 7] = {0}; if (LLVMGetNamedMetadataNumOperands(m, "air.language_version") > 8) return; LLVMGetNamedMetadataOperands(m, "air.language_version", l); if (l[0] && LLVMGetMDNodeNumOperands(l[0]) == 4) { Value *o[4]; LLVMGetMDNodeOperands(l[0], o); if (!says(o[0], "Metal", 5)) for (unsigned i = 0; i < 4; i++) replace(LLVMValueAsMetadata(l[0]), i, LLVMValueAsMetadata(v[i])); } } }

// "Multiply and add" is air.mad there and air.fma in Metal's shaders.
static void names(Module *m) {
    for (Value *f = LLVMGetFirstFunction(m); f; f = LLVMGetNextFunction(f)) { size_t n = 0; const char *s = LLVMGetValueName2(f, &n); char t[32]; if (n < 9 || n >= sizeof t || memcmp(s, "air.mad.", 8) || (s[8] != 'f' && s[8] != 'v')) continue;
        for (size_t i = 0; i < n; i++) t[i] = s[i]; t[n] = 0; if (t[n - 3] != 'f' && t[n - 2] != 'f') continue; t[4] = 'f'; t[5] = 'm'; t[6] = 'a'; Value *there = LLVMGetNamedFunction(m, t); if (there) LLVMReplaceAllUsesWith(f, there); else LLVMSetValueName2(f, t, n); } }

// What Metal calls a type: float2, half4, uint
static unsigned called(Type *t, char *o) {
    enum { HALF = 1, FLOAT = 2, INTEGER = 8, VECTOR = 13 }; unsigned many = 1; if (LLVMGetTypeKind(t) == VECTOR) { many = LLVMGetVectorSize(t); t = LLVMGetElementType(t); } const int k = LLVMGetTypeKind(t);
    const char *s = k == HALF ? "half" : k == FLOAT ? "float" : k != INTEGER ? 0 : LLVMGetIntTypeWidth(t) == 32 ? "uint" : LLVMGetIntTypeWidth(t) == 16 ? "ushort" : LLVMGetIntTypeWidth(t) == 1 ? "bool" : 0; if (!s || many > 4) return 0; unsigned n = 0; while (s[n]) { o[n] = s[n]; n++; } if (many > 1) o[n++] = (char)('0' + many); return n; }
static Type *made(Value *f, unsigned j) { enum { STRUCT = 10 }; Type *t = LLVMGetReturnType(LLVMGlobalGetValueType(f)); return LLVMGetTypeKind(t) != STRUCT ? j ? 0 : t : j < LLVMCountStructElementTypes(t) ? LLVMStructGetTypeAtIndex(t, j) : 0; }

// What OpenGL sees lies between the depths -1 and 1, for Metal between 0 and 1. Apple's GPUs have a switch for it; here the vertex shader's depth moves, and the GPU library takes the viewport accordingly.
static void depth(Module *m) {
    Value *l[8], *o[4]; const unsigned n = LLVMGetNamedMetadataNumOperands(m, "air.language_version"); if (!n || n > 8) return; LLVMGetNamedMetadataOperands(m, "air.language_version", l); if (!l[0] || LLVMGetMDNodeNumOperands(l[0]) != 4) return; LLVMGetMDNodeOperands(l[0], o); if (says(o[0], "Metal", 5) || LLVMGetNamedMetadataNumOperands(m, "air.vertex") != 1) return;
    LLVMGetNamedMetadataOperands(m, "air.vertex", l); if (!l[0] || LLVMGetMDNodeNumOperands(l[0]) != 3) return; LLVMGetMDNodeOperands(l[0], o); Value *f = o[0]; const unsigned k = o[1] ? LLVMGetMDNodeNumOperands(o[1]) : 0; if (!f || !k || k > 64) return; Value *out[64]; LLVMGetMDNodeOperands(o[1], out);
    unsigned at = 0; for (; at < k; at++) { Value *w[24]; const unsigned z = out[at] ? LLVMGetMDNodeNumOperands(out[at]) : 0; if (z && z <= 24 && (LLVMGetMDNodeOperands(out[at], w), says(w[0], "air.position", 12))) break; } Type *t = at < k ? made(f, at) : 0; char name[8]; if (!t || called(t, name) != 6 || memcmp(name, "float4", 6)) return;
    enum { STRUCT = 10 }; const int alone = LLVMGetTypeKind(LLVMGetReturnType(LLVMGlobalGetValueType(f))) != STRUCT; Context *c = LLVMGetModuleContext(m); Type *u = LLVMInt32TypeInContext(c); Builder *b = LLVMCreateBuilderInContext(c); Value *two = LLVMConstInt(u, 2, 0), *three = LLVMConstInt(u, 3, 0);
    for (Block *q = LLVMGetFirstBasicBlock(f); q; q = LLVMGetNextBasicBlock(q)) { Value *r = LLVMGetBasicBlockTerminator(q); if (!r || !LLVMIsAReturnInst(r) || LLVMGetNumOperands(r) != 1) continue; Value *v = LLVMGetOperand(r, 0); LLVMPositionBuilderBefore(b, r); Value *p = alone ? v : LLVMBuildExtractValue(b, v, at, "");
        Value *z = LLVMBuildFMul(b, LLVMBuildFAdd(b, LLVMBuildExtractElement(b, p, two, ""), LLVMBuildExtractElement(b, p, three, ""), ""), LLVMConstReal(LLVMFloatTypeInContext(c), .5), ""); p = LLVMBuildInsertElement(b, p, z, two, ""); LLVMSetOperand(r, 0, alone ? p : LLVMBuildInsertValue(b, v, p, at, "")); }
    LLVMDisposeBuilder(b); }

// Nor do they say all that Metal says of what goes in and out, where the library's writer reads on: the names, and of a buffer what is in it (here always a list of float4).
static void complete(Module *m, const char *kind) {
    const unsigned n = LLVMGetNamedMetadataNumOperands(m, kind); if (!n) return; Context *c = LLVMGetModuleContext(m); Type *t = LLVMInt32TypeInContext(c); Value **fs = malloc(n * sizeof *fs); LLVMGetNamedMetadataOperands(m, kind, fs);
#define SAY(s) (o[e++] = LLVMMDStringInContext(c, s, sizeof s - 1))
#define NUM(x) (o[e++] = LLVMConstInt(t, x, 0))
    for (unsigned i = 0; i < n; i++) for (unsigned in = 0; in < 2; in++) { Value *part[8]; const unsigned parts = fs[i] ? LLVMGetMDNodeNumOperands(fs[i]) : 0; if (parts < 3 || parts > 8) continue;       // the function, what comes out, what goes in
        LLVMGetMDNodeOperands(fs[i], part); const unsigned k = part[1 + in] ? LLVMGetMDNodeNumOperands(part[1 + in]) : 0; if (!k) continue; Value **a = malloc(k * sizeof *a); LLVMGetMDNodeOperands(part[1 + in], a); int changed = 0;
        for (unsigned j = 0; j < k; j++) { const unsigned z = a[j] ? LLVMGetMDNodeNumOperands(a[j]) : 0; if (z <= in || z > 24) continue; Value *o[36]; unsigned e = z; LLVMGetMDNodeOperands(a[j], o); int size = 0, type = 0, name = 0; for (unsigned q = in; q < z; q++) { size |= says(o[q], "air.arg_type_size", 17); type |= says(o[q], "air.arg_type_name", 17); name |= says(o[q], "air.arg_name", 12); }
            if (name) continue; const int sampler = in && says(o[1], "air.sampler", 11);
            if (in && !size && !type && says(o[1], "air.buffer", 10)) { const unsigned at = (unsigned)LLVMConstIntGetZExtValue(o[0]); if (at >= LLVMCountParams(part[0])) continue; const unsigned space = LLVMGetPointerAddressSpace(LLVMTypeOf(LLVMGetParam(part[0], at))); SAY("air.address_space"); NUM(space); SAY("air.arg_type_size"); NUM(16); SAY("air.arg_type_align_size"); NUM(16); }
            if (!type) { SAY("air.arg_type_name"); char w[8]; const unsigned at = in ? (unsigned)LLVMConstIntGetZExtValue(o[0]) : j; Type *own = !in ? made(part[0], j) : at < LLVMCountParams(part[0]) ? LLVMTypeOf(LLVMGetParam(part[0], at)) : 0; const unsigned l = own ? called(own, w) : 0;
                if (sampler) SAY("sampler"); else if (l) o[e++] = LLVMMDStringInContext(c, w, l); else SAY("float4"); }
            const char id[3] = {in ? 'i' : 'o', (char)('a' + j / 26 % 26), (char)('a' + j % 26)}; SAY("air.arg_name"); o[e++] = LLVMMDStringInContext(c, id, 3); a[j] = LLVMMDNodeInContext(c, o, e); changed = 1; }
        if (changed) replace(LLVMValueAsMetadata(fs[i]), 1 + in, LLVMValueAsMetadata(LLVMMDNodeInContext(c, a, k))); free(a); }
    free(fs); }

API Compiler *MTLCompilerCreate(const uint64_t *target, size_t size) { if (size != 8) return 0; Compiler *c = malloc(sizeof *c); c->reply = 0; c->target = *target; c->gpu = MTLGPUCompilerCreate(1); return c; }
API void MTLCompilerReleaseReply(Compiler *c) { if (c && c->reply) { LLVMDisposeMemoryBuffer(c->reply); c->reply = 0; } }
API void MTLCompilerDelete(Compiler *c) { if (c) { MTLCompilerReleaseReply(c); if (c->gpu) MTLGPUCompilerDestroy(c->gpu); free(c); } }
API int MTLCompilerBuildRequestWithOptions(Compiler *c, const void *options, size_t optionsSize, unsigned flags, Module *m, const void **out, size_t *outSize, const void **reflection, size_t *reflectionSize, const void **stats, size_t *statsSize, const char **error) {
    c->reply = 0; if (!m) { *error = "no shader"; return 1; } names(m); depth(m); versions(m); complete(m, "air.vertex"); complete(m, "air.fragment"); complete(m, "air.kernel");
    if (!MTLDowngradeAIRModule(m, c->target, 0)) { *error = 0; return 0; }
    Value *f = entry(m, "air.vertex"); if (!f) f = entry(m, "air.fragment"); if (!f) f = entry(m, "air.kernel");
    size_t n = 0; const char *s = f ? LLVMGetValueName2(f, &n) : 0; char *name = malloc(n + 1); if (s) memcpy(name, s, n); else n = 0; name[n] = 0; const char *target = LLVMGetTarget(m);
    Shared *shared = LLVMExtraMakeSharedModule(m); Lib *lib = MTLMetalLibCreateExecutableWithTriple(name, target);
    if (lib) { MTLMetalLibInsertFunction(lib, MTLMetalFunctionCreate(shared, name)); c->reply = MTLWriteMetalLibToMemoryBuffer(lib); }
    LLVMExtraDisposeSharedModule(shared); free(name); if (!c->reply) { *error = "the shader library cannot be written"; return 1; }
    *out = LLVMGetBufferStart(c->reply); *outSize = LLVMGetBufferSize(c->reply); *reflection = 0; *reflectionSize = 0; *stats = 0; *statsSize = 0; *error = 0; return 0; }
