#pragma once

#include <NAS2D/Renderer/Renderer.h>

#include <array>
#include <string>
#include <vector>


using SDL_GLContext = void*;


namespace NAS2D
{
	class Configuration;


	class RendererWebGL : public Renderer
	{
	public:
		struct Options
		{
			Vector<int> resolution;
			bool fullscreen;
			bool vsync;
		};

		static Options ReadConfigurationOptions();
		static Options ReadConfigurationOptions(const Configuration& configuration);
		static void WriteConfigurationOptions(const Options& options);

		RendererWebGL() = delete;
		explicit RendererWebGL(const std::string& title);
		RendererWebGL(const std::string& title, const Options& options);
		RendererWebGL(const RendererWebGL& other) = delete;
		RendererWebGL(RendererWebGL&& other) = delete;
		RendererWebGL& operator=(const RendererWebGL& rhs) = delete;
		RendererWebGL& operator=(RendererWebGL&& rhs) = delete;
		~RendererWebGL() override;

		std::string getVendor();
		std::string getRenderer();
		std::string getDriverVersion();
		std::string getShaderVersion();

		void drawImage(const Image& image, Point<float> position, float scale = 1.0, Color color = Color::Normal) override;
		void drawSubImage(const Image& image, Point<float> raster, const Rectangle<float>& subImageRect, Color color = Color::Normal) override;
		void drawSubImageRotated(const Image& image, Point<float> raster, const Rectangle<float>& subImageRect, Angle angle, Color color = Color::Normal) override;
		void drawImageRotated(const Image& image, Point<float> position, Angle angle, Color color = Color::Normal, float scale = 1.0f) override;
		void drawImageStretched(const Image& image, const Rectangle<float>& rect, Color color = Color::Normal) override;
		void drawImageRepeated(const Image& image, const Rectangle<float>& rect) override;
		void drawSubImageRepeated(const Image& image, const Rectangle<float>& destination, const Rectangle<float>& source) override;
		void drawImageToImage(const Image& source, const Image& destination, Point<float> dstPoint) override;

		void drawPoint(Point<float> position, Color color = Color::White) override;
		void drawLine(Point<float> startPosition, Point<float> endPosition, Color color = Color::White, int line_width = 1) override;
		void drawBox(const Rectangle<float>& rect, Color color = Color::White) override;
		void drawBoxFilled(const Rectangle<float>& rect, Color color = Color::White) override;
		void drawCircle(Point<float> position, float radius, Color color, int num_segments = 10, Vector<float> scale = Vector{1.0f, 1.0f}) override;
		void drawGradient(const Rectangle<float>& rect, Color c1, Color c2, Color c3, Color c4) override;
		void drawText(const Font& font, std::string_view text, Point<float> position, Color color = Color::White) override;

		void clearScreen(Color color = Color::Black) override;
		void clipRect(const Rectangle<float>& rect) override;
		void clipRectClear() override;
		void update() override;

		void setViewport(const Rectangle<int>& viewport) override;
		void setOrthoProjection(const Rectangle<float>& orthoBounds) override;

	private:
		struct Vertex
		{
			float x;
			float y;
			float u;
			float v;
			float r;
			float g;
			float b;
			float a;
		};

		void initGL();
		void initShaders();
		void initSdl(Vector<int> resolution, bool fullscreen);
		void initSdlGL(bool vsync);
		void initVideo(Vector<int> resolution, bool fullscreen, bool vsync);
		void onResize(Vector<int> newSize) override;

		void useColorProgram();
		void useTexturedProgram(unsigned int textureId, Vector<float> texSize = {1.0f, 1.0f}, Vector<float> texelsPerPixel = {1.0f, 1.0f});
		Vector<float> computeTexelsPerPixel(Vector<float> texSpan, Vector<float> dstSpan) const;
		void submitVertices(unsigned int mode, const std::vector<Vertex>& vertices);
		void submitVertices(unsigned int mode, const Vertex* vertices, std::size_t count);
		void appendQuad(
			std::vector<Vertex>& out,
			const Rectangle<float>& dst,
			const Rectangle<float>& uv,
			Color color
		) const;

		SDL_GLContext sdlOglContext{};
		unsigned int mColorProgram{0};
		unsigned int mTexProgram{0};
		unsigned int mVbo{0};
		int mColorPosLoc{-1};
		int mColorColLoc{-1};
		int mColorProjLoc{-1};
		int mTexPosLoc{-1};
		int mTexUvLoc{-1};
		int mTexColLoc{-1};
		int mTexProjLoc{-1};
		int mTexSamplerLoc{-1};
		int mTexSizeLoc{-1};
		int mTexelsPerPixelLoc{-1};
		std::array<float, 16> mProjection{};
		std::vector<Vertex> mBatch;
		Vector<int> mDrawableSize{1, 1};
		Vector<float> mOrthoSize{1.0f, 1.0f};
	};
}
