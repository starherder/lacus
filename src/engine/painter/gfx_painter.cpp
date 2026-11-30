#include "gfx_painter.h"
#include "engine/application.h"
#include "engine/texture.h"
#include "engine/font.h"

#include "SDL3_gfx/SDL3_gfxPrimitives.h"

#include <cmath>

#define fail_return(p) if(!p) {return;}

namespace engine
{
	namespace
	{
		// 取矩形绕中心旋转后的四个角：左上、右上、右下、左下
		void makeRotatedCorners(const Rect& rect, float radian, Vec2 out[4])
		{
			const Vec2 center = { rect.x + rect.w * 0.5f, rect.y + rect.h * 0.5f };
			const Vec2 corners[4] = {
				{ rect.x,          rect.y          },
				{ rect.x + rect.w, rect.y          },
				{ rect.x + rect.w, rect.y + rect.h },
				{ rect.x,          rect.y + rect.h }
			};

			for (int i = 0; i < 4; ++i)
			{
				out[i] = Geometry::RotatePoint(corners[i], center, radian);
			}
		}
	}

	GfxPainter::GfxPainter(Application& app) : IPainter(app)
	{
	}

	GfxPainter::~GfxPainter()
	{
	}

	void GfxPainter::init()
	{
	}

	void GfxPainter::quit()
	{
	}

	void GfxPainter::preFrame()
	{
	}

	void GfxPainter::postFrame()
	{
	}

	void GfxPainter::setClearColor(const Color& color)
	{
		_application.renderer().setDrawColor(color);
	}

	void GfxPainter::pushClipRect(const Rect& rect)
	{
		_clipStack.push(rect);

		_application.renderer().setClipRect(rect);
	}

	void GfxPainter::popClipRect()
	{
		if (_clipStack.empty())
		{
			return;
		}

		_clipStack.pop();
		if (_clipStack.empty())
		{
			auto size = _application.window().getSize();
			_application.renderer().setClipRect({Vec2{0.0f, 0.0f}, Vec2{(float)size.x, (float)size.y}});
		}
		else
		{
			_application.renderer().setClipRect(_clipStack.top());
		}
	}

	void GfxPainter::fillRect(const Color& color, const Rect& rect, float round, float radian)
	{
		if (std::abs(radian) > 1e-6f)
		{
			// 旋转时放弃圆角，用两个三角形填充
			Vec2 corners[4];
			makeRotatedCorners(rect, radian, corners);

			const SDL_FColor fcolor = (SDL_FColor)color;

			SDL_Vertex vertices[4];
			for (int i = 0; i < 4; ++i)
			{
				vertices[i].position = { corners[i].x, corners[i].y };
				vertices[i].color = fcolor;
				vertices[i].tex_coord = { 0.0f, 0.0f };
			}

			const int indices[6] = { 0, 1, 2, 0, 2, 3 };
			_application.renderer().drawGeometry(nullptr, vertices, 4, indices, 6);
			return;
		}

		auto cint = color.toUint32();

		auto sdlRenderer = _application.renderer().getSdlRenderer();

		float left = rect.pos().x;
		float top = rect.pos().y;
		float right = left + rect.size().x;
		float bottom = top + rect.size().y;

		if (round > 0)
		{
			roundedBoxRGBA(sdlRenderer, left, top, right, bottom, round, color.r, color.g, color.b, color.a);
		}
		else
		{
			boxRGBA(sdlRenderer, left, top, right, bottom, color.r, color.g, color.b, color.a);
		}
	}

	void GfxPainter::drawRect(const Color& color, const Rect& rect, float round, float thickness, float radian)
	{
		if (std::abs(radian) > 1e-6f)
		{
			// 旋转时放弃圆角
			Vec2 corners[4];
			makeRotatedCorners(rect, radian, corners);

			for (int i = 0; i < 4; ++i)
			{
				drawLine(color, corners[i], corners[(i + 1) % 4], thickness);
			}
			return;
		}

		auto sdlRenderer = _application.renderer().getSdlRenderer();

		float left = rect.pos().x;
		float top = rect.pos().y;
		float right = left + rect.size().x;
		float bottom = top + rect.size().y;

		if (round > 0)
		{
			roundedRectangleRGBA(sdlRenderer, left, top, right, bottom, round, color.r, color.g, color.b, color.a);
		}
		else
		{
			rectangleRGBA(sdlRenderer, left, top, right, bottom, color.r, color.g, color.b, color.a);
		}
	}

	void GfxPainter::drawCircle(const Color& color, const Vec2& center, float radius, int segment, float thickness)
	{
		auto sdlRenderer = _application.renderer().getSdlRenderer();

		if (_antiAliased) 
		{
			aacircleRGBA(sdlRenderer, center.x, center.y, radius, color.r, color.g, color.b, color.a);
		}
		else 
		{
			circleRGBA(sdlRenderer, center.x, center.y, radius, color.r, color.g, color.b, color.a);
		}
	}

	void GfxPainter::fillCircle(const Color& color, const Vec2& center, float radius, int segment)
	{
		auto sdlRenderer = _application.renderer().getSdlRenderer();
		filledCircleRGBA(sdlRenderer, center.x, center.y, radius, color.r, color.g, color.b, color.a);
	}

	void GfxPainter::drawTriangle(const Color& color, const Vec2& p1, const Vec2& p2, const Vec2& p3, float thickness)
	{
		auto sdlRenderer = _application.renderer().getSdlRenderer();

		if (_antiAliased) 
		{
			aatrigonRGBA(sdlRenderer, p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, color.r, color.g, color.b, color.a);
		}
		else 
		{
			trigonRGBA(sdlRenderer, p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, color.r, color.g, color.b, color.a);
		}
	}

	void GfxPainter::fillTriangle(const Color& color, const Vec2& p1, const Vec2& p2, const Vec2& p3)
	{
		auto sdlRenderer = _application.renderer().getSdlRenderer();
		filledTrigonRGBA(sdlRenderer, p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, color.r, color.g, color.b, color.a);
	}

	void GfxPainter::drawLine(const Color& color, const Vec2& beginPos, const Vec2& endPos, float lineWidth)
	{
		auto sdlRenderer = _application.renderer().getSdlRenderer();

		if (lineWidth > 0.0f) 
		{
			thickLineRGBA(sdlRenderer, beginPos.x, beginPos.y, endPos.x, endPos.y, lineWidth, color.r, color.g, color.b, color.a);
		}
		else
		{
			if (_antiAliased)
			{
				aalineRGBA(sdlRenderer, beginPos.x, beginPos.y, endPos.x, endPos.y, color.r, color.g, color.b, color.a);
			}
			else
			{
				lineRGBA(sdlRenderer, beginPos.x, beginPos.y, endPos.x, endPos.y, color.r, color.g, color.b, color.a);
			}
		}
	}

	void GfxPainter::drawLines(const Color& color, const Vec2* points, int point_count, bool closed, float thickness)
	{
		// TODO: 
	}

	void GfxPainter::drawTexTile(TexTile* pTexTile, const Rect& dst, float radian, float round, const Color& color)
	{
		drawTexture(pTexTile->texture(), pTexTile->rect(), dst, round, color);
	}

	void GfxPainter::drawTexture(Texture* pTexture, const Rect& src, const Rect& dst, float round, const Color& color)
	{
		fail_return(pTexture);

		_application.renderer().drawTexture(pTexture, src, dst);
	}

	void GfxPainter::drawTextureUV(Texture* pTexture, const Rect& uv, const Rect& dst, float round, const Color& color)
	{
		fail_return(pTexture);

		auto sz = pTexture->size();
		Rect src = { uv.x * sz.x, uv.y * sz.y, uv.w * sz.x, uv.h * sz.y };
		_application.renderer().drawTexture(pTexture, src, dst);
	}

	void GfxPainter::drawGeometry(Texture* texture, const Vertex* vertices, int num_vertices,
								const int* indices, int num_indices, const Vec2& pos, float scale, BlendMode blendMode)
	{
		if (!vertices || num_vertices <= 0)
		{
			return;
		}

		auto& renderer = _application.renderer();
		const bool hasTexture = texture && texture->texture();
		const BlendMode oldBlendMode = hasTexture ? renderer.getTextureBlendMode(texture) : BlendMode::Blend;
		if (hasTexture)
		{
			renderer.setTextureBlendMode(texture, blendMode);
		}

		if (pos == Vec2{ 0.0f, 0.0f } && scale == 1.0f)
		{
			renderer.drawGeometry(texture, vertices, num_vertices, indices, num_indices);
			if (hasTexture)
			{
				renderer.setTextureBlendMode(texture, oldBlendMode);
			}
			return;
		}

		_geometryVertices.assign(vertices, vertices + num_vertices);
		for (Vertex& vertex : _geometryVertices)
		{
			vertex.position.x = pos.x + vertex.position.x * scale;
			vertex.position.y = pos.y + vertex.position.y * scale;
		}

		renderer.drawGeometry(texture, _geometryVertices.data(), (int)_geometryVertices.size(), indices, num_indices);

		if (hasTexture)
		{
			renderer.setTextureBlendMode(texture, oldBlendMode);
		}
	}

	void GfxPainter::drawText(const std::string& text, Font* font, const Vec2& pos, const Color& color, float wrap_line)
	{
		_application.renderer().drawText(text, font, pos, color);
	}

	void GfxPainter::setAntiAlaised(bool anti_aliased)
	{
		_antiAliased = anti_aliased;
	}

}
