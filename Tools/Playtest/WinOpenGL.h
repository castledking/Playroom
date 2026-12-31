#pragma once
#include <SDL_opengl.h>
#include <SDL_video.h>
#include <stdexcept>
#include <string>

// Windows exports only OpenGL 1.1 from opengl32. Resolve newer entry points
// through SDL once the playtest's GL context is current.
namespace {
#define PLAYROOM_GL_FUNCTIONS(X)                                                                                  \
    X(glAttachShader, PFNGLATTACHSHADERPROC)                                                                      \
    X(glBindBuffer, PFNGLBINDBUFFERPROC)                                                                          \
    X(glBindFramebuffer, PFNGLBINDFRAMEBUFFERPROC)                                                                \
    X(glBindVertexArray, PFNGLBINDVERTEXARRAYPROC)                                                                \
    X(glBlitFramebuffer, PFNGLBLITFRAMEBUFFERPROC)                                                                \
    X(glBufferData, PFNGLBUFFERDATAPROC)                                                                          \
    X(glCheckFramebufferStatus, PFNGLCHECKFRAMEBUFFERSTATUSPROC)                                                  \
    X(glCompileShader, PFNGLCOMPILESHADERPROC)                                                                    \
    X(glCreateProgram, PFNGLCREATEPROGRAMPROC)                                                                    \
    X(glCreateShader, PFNGLCREATESHADERPROC)                                                                      \
    X(glDeleteBuffers, PFNGLDELETEBUFFERSPROC)                                                                    \
    X(glDeleteFramebuffers, PFNGLDELETEFRAMEBUFFERSPROC)                                                          \
    X(glDeleteProgram, PFNGLDELETEPROGRAMPROC)                                                                    \
    X(glDeleteShader, PFNGLDELETESHADERPROC)                                                                      \
    X(glDeleteVertexArrays, PFNGLDELETEVERTEXARRAYSPROC)                                                          \
    X(glDrawElementsInstanced, PFNGLDRAWELEMENTSINSTANCEDPROC)                                                    \
    X(glEnableVertexAttribArray, PFNGLENABLEVERTEXATTRIBARRAYPROC)                                                \
    X(glFramebufferTexture2D, PFNGLFRAMEBUFFERTEXTURE2DPROC)                                                      \
    X(glGenBuffers, PFNGLGENBUFFERSPROC)                                                                          \
    X(glGenFramebuffers, PFNGLGENFRAMEBUFFERSPROC)                                                                \
    X(glGenVertexArrays, PFNGLGENVERTEXARRAYSPROC)                                                                \
    X(glGenerateMipmap, PFNGLGENERATEMIPMAPPROC)                                                                  \
    X(glGetProgramInfoLog, PFNGLGETPROGRAMINFOLOGPROC)                                                            \
    X(glGetProgramiv, PFNGLGETPROGRAMIVPROC)                                                                      \
    X(glGetShaderInfoLog, PFNGLGETSHADERINFOLOGPROC)                                                              \
    X(glGetShaderiv, PFNGLGETSHADERIVPROC)                                                                        \
    X(glGetUniformLocation, PFNGLGETUNIFORMLOCATIONPROC)                                                          \
    X(glLinkProgram, PFNGLLINKPROGRAMPROC)                                                                        \
    X(glShaderSource, PFNGLSHADERSOURCEPROC)                                                                      \
    X(glUniform1f, PFNGLUNIFORM1FPROC)                                                                            \
    X(glUniform1i, PFNGLUNIFORM1IPROC)                                                                            \
    X(glUniform2f, PFNGLUNIFORM2FPROC)                                                                            \
    X(glUniform3f, PFNGLUNIFORM3FPROC)                                                                            \
    X(glUniform4f, PFNGLUNIFORM4FPROC)                                                                            \
    X(glUniformMatrix3fv, PFNGLUNIFORMMATRIX3FVPROC)                                                              \
    X(glUseProgram, PFNGLUSEPROGRAMPROC)                                                                          \
    X(glVertexAttribDivisor, PFNGLVERTEXATTRIBDIVISORPROC)                                                        \
    X(glVertexAttribPointer, PFNGLVERTEXATTRIBPOINTERPROC)

#define DECLARE_GL(name, type) type name = nullptr;
PLAYROOM_GL_FUNCTIONS(DECLARE_GL)
#undef DECLARE_GL

void loadOpenGL() {
#define LOAD_GL(name, type)                                                                                       \
    name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));                                                  \
    if (!name) {                                                                                                  \
        throw std::runtime_error(std::string("OpenGL function unavailable: ") + #name);                           \
    }
    PLAYROOM_GL_FUNCTIONS(LOAD_GL)
#undef LOAD_GL
}
#undef PLAYROOM_GL_FUNCTIONS
} // namespace
