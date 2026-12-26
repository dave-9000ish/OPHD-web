#pragma once

#include <GLES2/gl2.h>

#ifndef GL_BGRA
#define GL_BGRA GL_RGBA
#endif

#ifndef GL_BGR
#define GL_BGR GL_RGB
#endif

#ifndef GLEW_OK
#define GLEW_OK 0
#endif

inline GLenum glewInit()
{
	return GLEW_OK;
}
