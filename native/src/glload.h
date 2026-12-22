// AtomicsVoxelEngine native — minimal OpenGL 4.5 core loader (no third-party loader).
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include <cstdint>
#include <cstddef>

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;
typedef uint64_t GLuint64;
typedef int64_t GLint64;
typedef struct __GLsync* GLsync;

#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_SHADER_STORAGE_BUFFER 0x90D2
#define GL_UNIFORM_BUFFER 0x8A11
#define GL_DRAW_INDIRECT_BUFFER 0x8F3F
#define GL_DISPATCH_INDIRECT_BUFFER 0x90EE
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_STREAM_DRAW 0x88E0
#define GL_DYNAMIC_COPY 0x88EA
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPUTE_SHADER 0x91B9
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_ATTACHMENT1 0x8CE1
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_DEPTH_COMPONENT32F 0x8CAC
#define GL_R8 0x8229
#define GL_RED_INTEGER 0x8D94
#define GL_RGBA8 0x8058
#define GL_BGRA 0x80E1
#define GL_RGBA16F 0x881A
#define GL_RG 0x8227
#define GL_HALF_FLOAT 0x140B
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_INT_2_10_10_10_REV 0x8D9F
#define GL_UNSIGNED_INT_2_10_10_10_REV 0x8368
#define GL_SHADER_STORAGE_BARRIER_BIT 0x00002000
#define GL_COMMAND_BARRIER_BIT 0x00000040
#define GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT 0x00000001
#define GL_BUFFER_UPDATE_BARRIER_BIT 0x00000200
#define GL_ALL_BARRIER_BITS 0xFFFFFFFF
#define GL_MAP_READ_BIT 0x0001
#define GL_MAP_WRITE_BIT 0x0002
#define GL_MAP_PERSISTENT_BIT 0x0040
#define GL_MAP_COHERENT_BIT 0x0080
#define GL_DYNAMIC_STORAGE_BIT 0x0100
#define GL_CLIENT_STORAGE_BIT 0x0200
#define GL_SYNC_GPU_COMMANDS_COMPLETE 0x9117
#define GL_ALREADY_SIGNALED 0x911A
#define GL_CONDITION_SATISFIED 0x911C
#define GL_TIMEOUT_EXPIRED 0x911B
#define GL_TIME_ELAPSED 0x88BF
#define GL_TIMESTAMP 0x8E28
#define GL_QUERY_RESULT 0x8866
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#define GL_PROGRAM_POINT_SIZE 0x8642
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#define GL_DEBUG_OUTPUT 0x92E0
#define GL_DEBUG_OUTPUT_SYNCHRONOUS 0x8242
#define GL_DEBUG_SEVERITY_HIGH 0x9146
#define GL_R32UI 0x8236
#define GL_UNSIGNED_INT_24_8 0x84FA
#define GL_DEPTH_STENCIL 0x84F9
#ifndef GL_TEXTURE_2D_ARRAY
#define GL_TEXTURE_2D_ARRAY 0x8C1A
#endif
#ifndef GL_SRGB8_ALPHA8
#define GL_SRGB8_ALPHA8 0x8C43
#endif
#ifndef GL_MIRRORED_REPEAT
#define GL_MIRRORED_REPEAT 0x8370
#endif
#ifndef GL_TEXTURE3
#define GL_TEXTURE3 0x84C3
#endif

#define GL_R32F 0x822E
#define GL_TEXTURE_CUBE_MAP 0x8513
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X 0x8515
#define GL_TEXTURE_CUBE_MAP_SEAMLESS 0x884F
#define GL_TEXTURE_MAX_ANISOTROPY 0x84FE

#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001
#define WGL_CONTEXT_FLAGS_ARB 0x2094

#define GLFUNCS(X) \
  X(void, glGenBuffers, GLsizei, GLuint*) X(void, glDeleteBuffers, GLsizei, const GLuint*) \
  X(void, glBindBuffer, GLenum, GLuint) X(void, glBufferData, GLenum, GLsizeiptr, const void*, GLenum) \
  X(void, glBufferSubData, GLenum, GLintptr, GLsizeiptr, const void*) X(void, glBindBufferBase, GLenum, GLuint, GLuint) \
  X(void, glBufferStorage, GLenum, GLsizeiptr, const void*, GLbitfield) X(void*, glMapBufferRange, GLenum, GLintptr, GLsizeiptr, GLbitfield) \
  X(void, glCopyBufferSubData, GLenum, GLenum, GLintptr, GLintptr, GLsizeiptr) \
  X(void, glClearBufferData, GLenum, GLenum, GLenum, GLenum, const void*) \
  X(void, glGetBufferSubData, GLenum, GLintptr, GLsizeiptr, void*) \
  X(void, glGenVertexArrays, GLsizei, GLuint*) X(void, glDeleteVertexArrays, GLsizei, const GLuint*) X(void, glBindVertexArray, GLuint) \
  X(void, glEnableVertexAttribArray, GLuint) X(void, glVertexAttribPointer, GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) \
  X(void, glVertexAttribDivisor, GLuint, GLuint) \
  X(GLuint, glCreateShader, GLenum) X(void, glShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*) \
  X(void, glCompileShader, GLuint) X(void, glGetShaderiv, GLuint, GLenum, GLint*) X(void, glGetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) \
  X(GLuint, glCreateProgram) X(void, glAttachShader, GLuint, GLuint) X(void, glLinkProgram, GLuint) \
  X(void, glGetProgramiv, GLuint, GLenum, GLint*) X(void, glGetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) \
  X(void, glUseProgram, GLuint) X(void, glDeleteShader, GLuint) X(void, glDeleteProgram, GLuint) X(GLint, glGetUniformLocation, GLuint, const GLchar*) \
  X(void, glUniform1i, GLint, GLint) X(void, glUniform1f, GLint, GLfloat) X(void, glUniform1fv, GLint, GLsizei, const GLfloat*) X(void, glUniform2f, GLint, GLfloat, GLfloat) \
  X(void, glUniform1ui, GLint, GLuint) X(void, glUniform4f, GLint, GLfloat, GLfloat, GLfloat, GLfloat) \
  X(void, glUniform2i, GLint, GLint, GLint) X(void, glUniform3f, GLint, GLfloat, GLfloat, GLfloat)   X(void, glUniform3fv, GLint, GLsizei, const GLfloat*) X(void, glUniform4fv, GLint, GLsizei, const GLfloat*) \
  X(void, glUniformMatrix3fv, GLint, GLsizei, GLboolean, const GLfloat*) X(void, glUniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*) \
  X(void, glUniform4iv, GLint, GLsizei, const GLint*) X(void, glDispatchComputeIndirect, GLintptr) X(void, glDrawArraysIndirect, GLenum, const void*) \
  X(void, glDispatchCompute, GLuint, GLuint, GLuint) X(void, glMemoryBarrier, GLbitfield) \
  X(void, glGenFramebuffers, GLsizei, GLuint*) X(void, glDeleteFramebuffers, GLsizei, const GLuint*) X(void, glBindFramebuffer, GLenum, GLuint) \
  X(void, glFramebufferTexture2D, GLenum, GLenum, GLenum, GLuint, GLint) X(void, glDrawBuffers, GLsizei, const GLenum*) \
  X(GLenum, glCheckFramebufferStatus, GLenum) X(void, glGenerateMipmap, GLenum) X(void, glTexImage3D, GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) X(void, glTexSubImage3D, GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*) X(void, glUniform1iv, GLint, GLsizei, const GLint*) X(void, glBlitFramebuffer, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum) \
  X(void, glActiveTexture, GLenum) \
  X(void, glDrawElementsInstanced, GLenum, GLsizei, GLenum, const void*, GLsizei) \
  X(void, glDrawElementsIndirect, GLenum, GLenum, const void*) \
  X(void, glDrawArraysInstanced, GLenum, GLint, GLsizei, GLsizei) \
  X(GLsync, glFenceSync, GLenum, GLbitfield) X(GLenum, glClientWaitSync, GLsync, GLbitfield, GLuint64) X(void, glDeleteSync, GLsync) \
  X(void, glGenQueries, GLsizei, GLuint*) X(void, glBeginQuery, GLenum, GLuint) X(void, glEndQuery, GLenum) \
  X(void, glQueryCounter, GLuint, GLenum) X(void, glGetQueryObjectiv, GLuint, GLenum, GLint*) X(void, glGetQueryObjectui64v, GLuint, GLenum, GLuint64*)

#define GLDECL(ret, name, ...) typedef ret (APIENTRY* PFN_##name)(__VA_ARGS__); extern PFN_##name name;
GLFUNCS(GLDECL)
#undef GLDECL

bool glLoadAll();
