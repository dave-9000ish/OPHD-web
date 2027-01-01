#include "RendererWebGL.h"

#include <NAS2D/Configuration.h>
#include <NAS2D/EventHandler.h>
#include <NAS2D/Math/Angle.h>
#include <NAS2D/Math/Trig.h>
#include <NAS2D/Math/VectorSizeRange.h>
#include <NAS2D/Resource/Font.h>
#include <NAS2D/Resource/Image.h>
#include <NAS2D/Utility.h>

#include <GLES2/gl2.h>
#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>


using namespace NAS2D;


namespace
{
	const char* ColorVertexShader = R"(
		attribute vec2 aPos;
		attribute vec4 aColor;
		uniform mat4 uProj;
		varying vec4 vColor;
		void main() {
			gl_Position = uProj * vec4(aPos, 0.0, 1.0);
			gl_PointSize = 1.0;
			vColor = aColor;
		}
	)";

	const char* ColorFragmentShader = R"(
		precision mediump float;
		varying vec4 vColor;
		void main() {
			gl_FragColor = vColor;
		}
	)";

	const char* TexVertexShader = R"(
		attribute vec2 aPos;
		attribute vec2 aUv;
		attribute vec4 aColor;
		uniform mat4 uProj;
		varying vec2 vUv;
		varying vec4 vColor;
		void main() {
			gl_Position = uProj * vec4(aPos, 0.0, 1.0);
			vUv = aUv;
			vColor = aColor;
		}
	)";

	const char* TexFragmentShader = R"(
		precision highp float;
		uniform sampler2D uTex;
		uniform vec2 uTexSize;
		uniform vec2 uTexelsPerPixel;
		varying vec2 vUv;
		varying vec4 vColor;
		void main() {
			vec2 texel = vUv * uTexSize;
			vec2 seam = floor(texel + 0.5);
			vec2 fw = clamp(uTexelsPerPixel * 1.15, vec2(0.001), vec2(1.0));
			vec2 sharpUv = (seam + clamp((texel - seam) / fw, vec2(-0.5), vec2(0.5))) / uTexSize;
			gl_FragColor = texture2D(uTex, sharpUv) * vColor;
		}
	)";


	GLuint compileShader(GLenum type, const char* source)
	{
		GLuint shader = glCreateShader(type);
		glShaderSource(shader, 1, &source, nullptr);
		glCompileShader(shader);

		GLint ok = 0;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
		if (!ok)
		{
			char log[512]{};
			glGetShaderInfoLog(shader, static_cast<GLsizei>(sizeof(log)), nullptr, log);
			glDeleteShader(shader);
			throw std::runtime_error(std::string{"Shader compile failed: "} + log);
		}
		return shader;
	}


	GLuint linkProgram(const char* vsSrc, const char* fsSrc)
	{
		GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
		GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);

		GLuint program = glCreateProgram();
		glAttachShader(program, vs);
		glAttachShader(program, fs);
		glLinkProgram(program);

		glDeleteShader(vs);
		glDeleteShader(fs);

		GLint ok = 0;
		glGetProgramiv(program, GL_LINK_STATUS, &ok);
		if (!ok)
		{
			char log[512]{};
			glGetProgramInfoLog(program, static_cast<GLsizei>(sizeof(log)), nullptr, log);
			glDeleteProgram(program);
			throw std::runtime_error(std::string{"Program link failed: "} + log);
		}
		return program;
	}


	struct ImageAccess : public Image
	{
		static unsigned int texId(const Image& image)
		{
			return static_cast<const ImageAccess&>(image).textureId();
		}

		static unsigned int fboId(const Image& image)
		{
			return static_cast<const ImageAccess&>(image).frameBufferObjectId();
		}
	};


	std::string glString(GLenum name)
	{
		const auto apiResult = glGetString(name);
		return apiResult ? reinterpret_cast<const char*>(apiResult) : "";
	}
}


RendererWebGL::Options RendererWebGL::ReadConfigurationOptions()
{
	return ReadConfigurationOptions(Utility<Configuration>::get());
}


RendererWebGL::Options RendererWebGL::ReadConfigurationOptions(const Configuration& configuration)
{
	const auto& graphics = configuration["graphics"];
	return {
		{graphics.get<int>("screenwidth"), graphics.get<int>("screenheight")},
		graphics.get<bool>("fullscreen"),
		graphics.get<bool>("vsync"),
	};
}


void RendererWebGL::WriteConfigurationOptions(const Options& options)
{
	auto& graphics = Utility<Configuration>::get()["graphics"];
	graphics.set("screenwidth", options.resolution.x);
	graphics.set("screenheight", options.resolution.y);
	graphics.set("fullscreen", options.fullscreen);
	graphics.set("vsync", options.vsync);
}


RendererWebGL::RendererWebGL(const std::string& title) :
	RendererWebGL(title, ReadConfigurationOptions())
{
}


RendererWebGL::RendererWebGL(const std::string& title, const Options& options) :
	Renderer(title)
{
	initVideo(options.resolution, options.fullscreen, options.vsync);
}


RendererWebGL::~RendererWebGL()
{
	Utility<EventHandler>::get().windowResized().disconnect({this, &RendererWebGL::onResize});

	if (mVbo) { glDeleteBuffers(1, &mVbo); }
	if (mColorProgram) { glDeleteProgram(mColorProgram); }
	if (mTexProgram) { glDeleteProgram(mTexProgram); }

	if (sdlOglContext) { SDL_GL_DeleteContext(sdlOglContext); }
	if (window)
	{
		SDL_DestroyWindow(window);
		window = nullptr;
	}
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}


std::string RendererWebGL::getVendor() { return glString(GL_VENDOR); }
std::string RendererWebGL::getRenderer() { return glString(GL_RENDERER); }
std::string RendererWebGL::getDriverVersion() { return glString(GL_VERSION); }
std::string RendererWebGL::getShaderVersion() { return glString(GL_SHADING_LANGUAGE_VERSION); }


void RendererWebGL::initShaders()
{
	mColorProgram = linkProgram(ColorVertexShader, ColorFragmentShader);
	mColorPosLoc = glGetAttribLocation(mColorProgram, "aPos");
	mColorColLoc = glGetAttribLocation(mColorProgram, "aColor");
	mColorProjLoc = glGetUniformLocation(mColorProgram, "uProj");

	mTexProgram = linkProgram(TexVertexShader, TexFragmentShader);
	mTexPosLoc = glGetAttribLocation(mTexProgram, "aPos");
	mTexUvLoc = glGetAttribLocation(mTexProgram, "aUv");
	mTexColLoc = glGetAttribLocation(mTexProgram, "aColor");
	mTexProjLoc = glGetUniformLocation(mTexProgram, "uProj");
	mTexSamplerLoc = glGetUniformLocation(mTexProgram, "uTex");
	mTexSizeLoc = glGetUniformLocation(mTexProgram, "uTexSize");
	mTexelsPerPixelLoc = glGetUniformLocation(mTexProgram, "uTexelsPerPixel");

	glGenBuffers(1, &mVbo);
}


Vector<float> RendererWebGL::computeTexelsPerPixel(Vector<float> texSpan, Vector<float> dstSpan) const
{
	if (dstSpan.x <= 0.001f || dstSpan.y <= 0.001f || mOrthoSize.x <= 0.001f || mOrthoSize.y <= 0.001f)
	{
		return {1.0f, 1.0f};
	}
	const float physPerLogicalX = static_cast<float>(mDrawableSize.x) / mOrthoSize.x;
	const float physPerLogicalY = static_cast<float>(mDrawableSize.y) / mOrthoSize.y;
	const float physDstX = std::abs(dstSpan.x) * physPerLogicalX;
	const float physDstY = std::abs(dstSpan.y) * physPerLogicalY;
	if (physDstX <= 0.001f || physDstY <= 0.001f)
	{
		return {1.0f, 1.0f};
	}
	return {std::abs(texSpan.x) / physDstX, std::abs(texSpan.y) / physDstY};
}


void RendererWebGL::useColorProgram()
{
	glUseProgram(mColorProgram);
	glUniformMatrix4fv(mColorProjLoc, 1, GL_FALSE, mProjection.data());

	glBindBuffer(GL_ARRAY_BUFFER, mVbo);
	const auto stride = static_cast<GLsizei>(sizeof(Vertex));
	glEnableVertexAttribArray(static_cast<GLuint>(mColorPosLoc));
	glVertexAttribPointer(static_cast<GLuint>(mColorPosLoc), 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, x)));
	glEnableVertexAttribArray(static_cast<GLuint>(mColorColLoc));
	glVertexAttribPointer(static_cast<GLuint>(mColorColLoc), 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, r)));
}


void RendererWebGL::useTexturedProgram(unsigned int textureId, Vector<float> texSize, Vector<float> texelsPerPixel)
{
	glUseProgram(mTexProgram);
	glUniformMatrix4fv(mTexProjLoc, 1, GL_FALSE, mProjection.data());
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, textureId);
	glUniform1i(mTexSamplerLoc, 0);
	glUniform2f(mTexSizeLoc, std::max(1.0f, texSize.x), std::max(1.0f, texSize.y));
	glUniform2f(mTexelsPerPixelLoc, std::max(0.001f, texelsPerPixel.x), std::max(0.001f, texelsPerPixel.y));

	glBindBuffer(GL_ARRAY_BUFFER, mVbo);
	const auto stride = static_cast<GLsizei>(sizeof(Vertex));
	glEnableVertexAttribArray(static_cast<GLuint>(mTexPosLoc));
	glVertexAttribPointer(static_cast<GLuint>(mTexPosLoc), 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, x)));
	glEnableVertexAttribArray(static_cast<GLuint>(mTexUvLoc));
	glVertexAttribPointer(static_cast<GLuint>(mTexUvLoc), 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, u)));
	glEnableVertexAttribArray(static_cast<GLuint>(mTexColLoc));
	glVertexAttribPointer(static_cast<GLuint>(mTexColLoc), 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, r)));
}


void RendererWebGL::submitVertices(unsigned int mode, const std::vector<Vertex>& vertices)
{
	submitVertices(mode, vertices.data(), vertices.size());
}


void RendererWebGL::submitVertices(unsigned int mode, const Vertex* vertices, std::size_t count)
{
	if (!vertices || count == 0) { return; }
	glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(count * sizeof(Vertex)), vertices, GL_STREAM_DRAW);
	glDrawArrays(static_cast<GLenum>(mode), 0, static_cast<GLsizei>(count));
}


void RendererWebGL::appendQuad(std::vector<Vertex>& out, const Rectangle<float>& dst, const Rectangle<float>& uv, Color color) const
{
	const float r = static_cast<float>(color.red) / 255.0f;
	const float g = static_cast<float>(color.green) / 255.0f;
	const float b = static_cast<float>(color.blue) / 255.0f;
	const float a = static_cast<float>(color.alpha) / 255.0f;

	const float x1 = dst.position.x;
	const float y1 = dst.position.y;
	const float x2 = dst.endPoint().x;
	const float y2 = dst.endPoint().y;

	const float u1 = uv.position.x;
	const float v1 = uv.position.y;
	const float u2 = uv.endPoint().x;
	const float v2 = uv.endPoint().y;

	out.push_back({x1, y1, u1, v1, r, g, b, a});
	out.push_back({x1, y2, u1, v2, r, g, b, a});
	out.push_back({x2, y2, u2, v2, r, g, b, a});

	out.push_back({x2, y2, u2, v2, r, g, b, a});
	out.push_back({x2, y1, u2, v1, r, g, b, a});
	out.push_back({x1, y1, u1, v1, r, g, b, a});
}


void RendererWebGL::drawImage(const Image& image, Point<float> position, float scale, Color color)
{
	const auto texSize = image.size().to<float>();
	const auto dst = Rectangle<float>{position, texSize * scale};
	mBatch.clear();
	appendQuad(mBatch, dst, {{0.0f, 0.0f}, {1.0f, 1.0f}}, color);
	useTexturedProgram(ImageAccess::texId(image), texSize, computeTexelsPerPixel(texSize, dst.size));
	submitVertices(GL_TRIANGLES, mBatch);
}


void RendererWebGL::drawSubImage(const Image& image, Point<float> raster, const Rectangle<float>& subImageRect, Color color)
{
	const auto texSize = image.size().to<float>();
	const auto dst = Rectangle<float>{raster, subImageRect.size};
	const auto uv = subImageRect.skewInverseBy(texSize);
	mBatch.clear();
	appendQuad(mBatch, dst, uv, color);
	useTexturedProgram(ImageAccess::texId(image), texSize, computeTexelsPerPixel(subImageRect.size, dst.size));
	submitVertices(GL_TRIANGLES, mBatch);
}


void RendererWebGL::drawSubImageRotated(const Image& image, Point<float> raster, const Rectangle<float>& subImageRect, Angle angle, Color color)
{
	const auto halfSize = subImageRect.size / 2.0f;
	const auto center = raster + halfSize;
	const float rad = angle.radians();
	const float c = std::cos(rad);
	const float s = std::sin(rad);

	const auto rot = [&](float lx, float ly) -> Point<float> {
		return {center.x + lx * c - ly * s, center.y + lx * s + ly * c};
	};

	const auto p0 = rot(-halfSize.x, -halfSize.y);
	const auto p1 = rot(-halfSize.x, halfSize.y);
	const auto p2 = rot(halfSize.x, halfSize.y);
	const auto p3 = rot(halfSize.x, -halfSize.y);

	const auto uv = subImageRect.skewInverseBy(image.size().to<float>());
	const float u1 = uv.position.x;
	const float v1 = uv.position.y;
	const float u2 = uv.endPoint().x;
	const float v2 = uv.endPoint().y;

	const float r = static_cast<float>(color.red) / 255.0f;
	const float g = static_cast<float>(color.green) / 255.0f;
	const float b = static_cast<float>(color.blue) / 255.0f;
	const float a = static_cast<float>(color.alpha) / 255.0f;

	const Vertex verts[6]{
		{p0.x, p0.y, u1, v1, r, g, b, a},
		{p1.x, p1.y, u1, v2, r, g, b, a},
		{p2.x, p2.y, u2, v2, r, g, b, a},
		{p2.x, p2.y, u2, v2, r, g, b, a},
		{p3.x, p3.y, u2, v1, r, g, b, a},
		{p0.x, p0.y, u1, v1, r, g, b, a},
	};
	const auto texSize = image.size().to<float>();
	useTexturedProgram(ImageAccess::texId(image), texSize, computeTexelsPerPixel(subImageRect.size, subImageRect.size));
	submitVertices(GL_TRIANGLES, verts, 6);
}


void RendererWebGL::drawImageRotated(const Image& image, Point<float> position, Angle angle, Color color, float scale)
{
	const auto texSize = image.size().to<float>();
	const auto halfSize = texSize / 2.0f;
	const auto scaledHalf = halfSize * scale;
	const auto center = position + halfSize;
	const float rad = angle.radians();
	const float c = std::cos(rad);
	const float s = std::sin(rad);

	const auto rot = [&](float lx, float ly) -> Point<float> {
		return {center.x + lx * c - ly * s, center.y + lx * s + ly * c};
	};

	const auto p0 = rot(-scaledHalf.x, -scaledHalf.y);
	const auto p1 = rot(-scaledHalf.x, scaledHalf.y);
	const auto p2 = rot(scaledHalf.x, scaledHalf.y);
	const auto p3 = rot(scaledHalf.x, -scaledHalf.y);

	const float r = static_cast<float>(color.red) / 255.0f;
	const float g = static_cast<float>(color.green) / 255.0f;
	const float b = static_cast<float>(color.blue) / 255.0f;
	const float a = static_cast<float>(color.alpha) / 255.0f;

	const Vertex verts[6]{
		{p0.x, p0.y, 0.0f, 0.0f, r, g, b, a},
		{p1.x, p1.y, 0.0f, 1.0f, r, g, b, a},
		{p2.x, p2.y, 1.0f, 1.0f, r, g, b, a},
		{p2.x, p2.y, 1.0f, 1.0f, r, g, b, a},
		{p3.x, p3.y, 1.0f, 0.0f, r, g, b, a},
		{p0.x, p0.y, 0.0f, 0.0f, r, g, b, a},
	};
	useTexturedProgram(ImageAccess::texId(image), texSize, computeTexelsPerPixel(texSize, texSize * scale));
	submitVertices(GL_TRIANGLES, verts, 6);
}


void RendererWebGL::drawImageStretched(const Image& image, const Rectangle<float>& rect, Color color)
{
	const auto texSize = image.size().to<float>();
	mBatch.clear();
	appendQuad(mBatch, rect, {{0.0f, 0.0f}, {1.0f, 1.0f}}, color);
	useTexturedProgram(ImageAccess::texId(image), texSize, computeTexelsPerPixel(texSize, rect.size));
	submitVertices(GL_TRIANGLES, mBatch);
}


void RendererWebGL::drawImageRepeated(const Image& image, const Rectangle<float>& rect)
{
	// Tile manually so NPOT textures work seamlessly in WebGL 1 (no GL_REPEAT required).
	const auto tileSize = image.size().to<float>();
	if (tileSize.x <= 0.0f || tileSize.y <= 0.0f) { return; }

	clipRect(rect);
	mBatch.clear();
	for (float y = rect.position.y; y < rect.endPoint().y; y += tileSize.y)
	{
		for (float x = rect.position.x; x < rect.endPoint().x; x += tileSize.x)
		{
			appendQuad(mBatch, {{x, y}, tileSize}, {{0.0f, 0.0f}, {1.0f, 1.0f}}, Color::White);
		}
	}
	useTexturedProgram(ImageAccess::texId(image));
	submitVertices(GL_TRIANGLES, mBatch);
	clipRectClear();
}


void RendererWebGL::drawSubImageRepeated(const Image& image, const Rectangle<float>& destination, const Rectangle<float>& source)
{
	clipRect(destination);
	const auto uv = source.skewInverseBy(image.size().to<float>());
	mBatch.clear();
	const auto tileCountSize = destination.size.skewInverseBy(source.size).to<int>() + Vector{1, 1};
	for (const auto tileOffset : VectorSizeRange(tileCountSize))
	{
		const auto pos = destination.position + tileOffset.to<float>().skewBy(source.size);
		appendQuad(mBatch, {pos, source.size}, uv, Color::White);
	}
	useTexturedProgram(ImageAccess::texId(image));
	submitVertices(GL_TRIANGLES, mBatch);
	clipRectClear();
}


void RendererWebGL::drawImageToImage(const Image& source, const Image& destination, Point<float> dstPoint)
{
	const auto dstPointInt = dstPoint.to<int>();
	const auto sourceSize = source.size();
	const auto sourceBoundsInDestination = Rectangle{dstPointInt, sourceSize};
	const auto destinationBounds = Rectangle{Point{0, 0}, destination.size()};
	if (!sourceBoundsInDestination.overlaps(destinationBounds)) { return; }

	const auto availableSize = destinationBounds.endPoint() - dstPointInt;
	const auto clipSize = Vector{std::min(sourceSize.x, availableSize.x), std::min(sourceSize.y, availableSize.y)}.to<float>();

	const auto savedProj = mProjection;
	const auto savedOrthoSize = mOrthoSize;
	const auto savedSize = size();

	const GLuint fbo = ImageAccess::fboId(destination);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ImageAccess::texId(destination), 0);
	setViewport({{0, 0}, destination.size()});
	setOrthoProjection({{0.0f, 0.0f}, destination.size().to<float>()});

	mBatch.clear();
	appendQuad(mBatch, {{dstPoint.x, static_cast<float>(destination.size().y) - dstPoint.y}, {clipSize.x, -clipSize.y}}, {{0.0f, 0.0f}, {1.0f, 1.0f}}, Color::White);
	useTexturedProgram(ImageAccess::texId(source));
	submitVertices(GL_TRIANGLES, mBatch);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	setViewport({{0, 0}, mDrawableSize});
	mProjection = savedProj;
	mOrthoSize = savedOrthoSize;
}


void RendererWebGL::drawPoint(Point<float> position, Color color)
{
	const float r = static_cast<float>(color.red) / 255.0f;
	const float g = static_cast<float>(color.green) / 255.0f;
	const float b = static_cast<float>(color.blue) / 255.0f;
	const float a = static_cast<float>(color.alpha) / 255.0f;
	const Vertex v{position.x + 0.5f, position.y + 0.5f, 0.0f, 0.0f, r, g, b, a};
	useColorProgram();
	submitVertices(GL_POINTS, &v, 1);
}


void RendererWebGL::drawLine(Point<float> startPosition, Point<float> endPosition, Color color, int lineWidth)
{
	const float r = static_cast<float>(color.red) / 255.0f;
	const float g = static_cast<float>(color.green) / 255.0f;
	const float b = static_cast<float>(color.blue) / 255.0f;
	const float a = static_cast<float>(color.alpha) / 255.0f;

	const float x1 = startPosition.x + 0.5f;
	const float y1 = startPosition.y + 0.5f;
	const float x2 = endPosition.x + 0.5f;
	const float y2 = endPosition.y + 0.5f;

	useColorProgram();
	if (lineWidth <= 1)
	{
		const Vertex verts[2]{
			{x1, y1, 0.0f, 0.0f, r, g, b, a},
			{x2, y2, 0.0f, 0.0f, r, g, b, a},
		};
		submitVertices(GL_LINES, verts, 2);
		return;
	}

	const float dx = x2 - x1;
	const float dy = y2 - y1;
	const float len = std::sqrt(dx * dx + dy * dy);
	if (len <= 0.0001f) { return; }
	const float hw = static_cast<float>(lineWidth) * 0.5f;
	const float nx = -dy / len * hw;
	const float ny = dx / len * hw;

	const Vertex verts[6]{
		{x1 + nx, y1 + ny, 0.0f, 0.0f, r, g, b, a},
		{x1 - nx, y1 - ny, 0.0f, 0.0f, r, g, b, a},
		{x2 - nx, y2 - ny, 0.0f, 0.0f, r, g, b, a},
		{x2 - nx, y2 - ny, 0.0f, 0.0f, r, g, b, a},
		{x2 + nx, y2 + ny, 0.0f, 0.0f, r, g, b, a},
		{x1 + nx, y1 + ny, 0.0f, 0.0f, r, g, b, a},
	};
	submitVertices(GL_TRIANGLES, verts, 6);
}


void RendererWebGL::drawBox(const Rectangle<float>& rect, Color color)
{
	if (rect.empty()) { return; }
	const float r = static_cast<float>(color.red) / 255.0f;
	const float g = static_cast<float>(color.green) / 255.0f;
	const float b = static_cast<float>(color.blue) / 255.0f;
	const float a = static_cast<float>(color.alpha) / 255.0f;
	const float x1 = rect.position.x + 0.5f;
	const float y1 = rect.position.y + 0.5f;
	const float x2 = rect.endPoint().x - 0.5f;
	const float y2 = rect.endPoint().y - 0.5f;

	const Vertex verts[4]{
		{x1, y1, 0.0f, 0.0f, r, g, b, a},
		{x2, y1, 0.0f, 0.0f, r, g, b, a},
		{x2, y2, 0.0f, 0.0f, r, g, b, a},
		{x1, y2, 0.0f, 0.0f, r, g, b, a},
	};
	useColorProgram();
	submitVertices(GL_LINE_LOOP, verts, 4);
}


void RendererWebGL::drawBoxFilled(const Rectangle<float>& rect, Color color)
{
	if (rect.empty()) { return; }
	mBatch.clear();
	appendQuad(mBatch, rect, {{0.0f, 0.0f}, {1.0f, 1.0f}}, color);
	useColorProgram();
	submitVertices(GL_TRIANGLES, mBatch);
}


void RendererWebGL::drawCircle(Point<float> position, float radius, Color color, int numSegments, Vector<float> scale)
{
	if (numSegments < 3) { return; }
	const float r = static_cast<float>(color.red) / 255.0f;
	const float g = static_cast<float>(color.green) / 255.0f;
	const float b = static_cast<float>(color.blue) / 255.0f;
	const float a = static_cast<float>(color.alpha) / 255.0f;

	const auto theta = Angle::degrees(360) / static_cast<float>(numSegments);
	const auto direction = getDirectionVector(theta);
	auto offset = Vector<float>{radius, 0.0f};

	mBatch.clear();
	mBatch.reserve(static_cast<std::size_t>(numSegments));
	for (int i = 0; i < numSegments; ++i)
	{
		const auto pt = position + offset.skewBy(scale);
		mBatch.push_back({pt.x, pt.y, 0.0f, 0.0f, r, g, b, a});
		offset = {direction.x * offset.x - direction.y * offset.y, direction.y * offset.x + direction.x * offset.y};
	}

	useColorProgram();
	submitVertices(GL_LINE_LOOP, mBatch);
}


void RendererWebGL::drawGradient(const Rectangle<float>& rect, Color c1, Color c2, Color c3, Color c4)
{
	const float x1 = rect.position.x;
	const float y1 = rect.position.y;
	const float x2 = rect.endPoint().x;
	const float y2 = rect.endPoint().y;

	const auto mk = [](float x, float y, Color c) -> Vertex {
		return {
			x, y, 0.0f, 0.0f,
			static_cast<float>(c.red) / 255.0f,
			static_cast<float>(c.green) / 255.0f,
			static_cast<float>(c.blue) / 255.0f,
			static_cast<float>(c.alpha) / 255.0f,
		};
	};

	const Vertex verts[6]{
		mk(x1, y1, c1),
		mk(x1, y2, c2),
		mk(x2, y2, c3),
		mk(x2, y2, c3),
		mk(x2, y1, c4),
		mk(x1, y1, c1),
	};
	useColorProgram();
	submitVertices(GL_TRIANGLES, verts, 6);
}


void RendererWebGL::drawText(const Font& font, std::string_view text, Point<float> position, Color color)
{
	if (text.empty()) { return; }
	const auto& gml = font.metrics();
	if (gml.empty()) { return; }

	mBatch.clear();
	mBatch.reserve(text.size() * 6);
	Vector<float> offset{0.0f, 0.0f};
	const auto glyphCellSize = font.glyphCellSize().to<float>();

	for (auto character : text)
	{
		if (character == '\n')
		{
			offset.y += static_cast<float>(font.height());
			offset.x = 0.0f;
			continue;
		}
		const auto& gm = gml[std::clamp<std::size_t>(static_cast<uint8_t>(character), 0, 255)];
		const float adjustX = (gm.minX < 0) ? static_cast<float>(gm.minX) : 0.0f;
		appendQuad(mBatch, {{position.x + offset.x + adjustX, position.y + offset.y}, glyphCellSize}, gm.uvRect, color);
		offset.x += static_cast<float>(gm.advance);
	}

	if (!mBatch.empty())
	{
		useTexturedProgram(font.textureId());
		submitVertices(GL_TRIANGLES, mBatch);
	}
}


void RendererWebGL::clipRect(const Rectangle<float>& rect)
{
	const auto logical = size();
	const float scaleX = (logical.x > 0) ? (static_cast<float>(mDrawableSize.x) / static_cast<float>(logical.x)) : 1.0f;
	const float scaleY = (logical.y > 0) ? (static_cast<float>(mDrawableSize.y) / static_cast<float>(logical.y)) : 1.0f;
	const int sx = static_cast<int>(std::floor(rect.position.x * scaleX));
	const int sy = static_cast<int>(std::floor((static_cast<float>(logical.y) - (rect.position.y + rect.size.y)) * scaleY));
	const int sw = static_cast<int>(std::ceil(rect.size.x * scaleX));
	const int sh = static_cast<int>(std::ceil(rect.size.y * scaleY));
	glScissor(sx, sy, sw, sh);
	glEnable(GL_SCISSOR_TEST);
}


void RendererWebGL::clipRectClear()
{
	glDisable(GL_SCISSOR_TEST);
}


void RendererWebGL::clearScreen(Color color)
{
	glClearColor(
		static_cast<float>(color.red) / 255.0f,
		static_cast<float>(color.green) / 255.0f,
		static_cast<float>(color.blue) / 255.0f,
		static_cast<float>(color.alpha) / 255.0f
	);
	glClear(GL_COLOR_BUFFER_BIT);
}


void RendererWebGL::update()
{
	SDL_GL_SwapWindow(window);
}


void RendererWebGL::onResize(Vector<int> newSize)
{
	int drawableW = newSize.x;
	int drawableH = newSize.y;
	if (window)
	{
		SDL_GL_GetDrawableSize(window, &drawableW, &drawableH);
	}
	mDrawableSize = {std::max(1, drawableW), std::max(1, drawableH)};
	setResolution(newSize);
	setViewport({{0, 0}, mDrawableSize});
	setOrthoProjection({{0.0f, 0.0f}, newSize.to<float>()});
}


void RendererWebGL::setViewport(const Rectangle<int>& viewport)
{
	glViewport(viewport.position.x, viewport.position.y, viewport.size.x, viewport.size.y);
}


void RendererWebGL::setOrthoProjection(const Rectangle<float>& orthoBounds)
{
	mOrthoSize = {std::abs(orthoBounds.size.x), std::abs(orthoBounds.size.y)};
	const float l = orthoBounds.position.x;
	const float r = orthoBounds.endPoint().x;
	const float b = orthoBounds.endPoint().y;
	const float t = orthoBounds.position.y;
	const float n = -1.0f;
	const float f = 1.0f;

	mProjection = {
		2.0f / (r - l), 0.0f, 0.0f, 0.0f,
		0.0f, 2.0f / (t - b), 0.0f, 0.0f,
		0.0f, 0.0f, -2.0f / (f - n), 0.0f,
		-(r + l) / (r - l), -(t + b) / (t - b), -(f + n) / (f - n), 1.0f,
	};
}


void RendererWebGL::initGL()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_DEPTH_TEST);

	initShaders();
	RendererWebGL::onResize(size());
}


void RendererWebGL::initSdl(Vector<int> resolution, bool fullscreen)
{
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) < 0)
	{
		throw std::runtime_error("SDL video initialization failed: " + std::string{SDL_GetError()});
	}

	const Uint32 sdlFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
	window = SDL_CreateWindow(title().c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, resolution.x, resolution.y, sdlFlags);
	if (!window)
	{
		throw std::runtime_error("Failed to create SDL window: " + std::string{SDL_GetError()});
	}

	mResolution = resolution;
	SDL_ShowCursor(true);
}


void RendererWebGL::initSdlGL(bool vsync)
{
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

	sdlOglContext = SDL_GL_CreateContext(window);
	if (!sdlOglContext)
	{
		throw std::runtime_error("Failed to create WebGL context: " + std::string{SDL_GetError()});
	}

	SDL_GL_SetSwapInterval(vsync ? 1 : 0);
}


void RendererWebGL::initVideo(Vector<int> resolution, bool fullscreen, bool vsync)
{
	initSdl(resolution, fullscreen);
	initSdlGL(vsync);
	initGL();

	Utility<EventHandler>::get().windowResized().connect({this, &RendererWebGL::onResize});
}
