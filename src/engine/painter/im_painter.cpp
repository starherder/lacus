#include "im_painter.h"
#include "engine/application.h"
#include "engine/render.h"
#include "engine/texture.h"
#include "engine/font.h"

#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_sdl3.h"
#include "imgui/backends/imgui_impl_sdlrenderer3.h"

#define float_epsilon  0.00001
#define fail_return(p) if(!p) {return;}

inline bool float_euqal(float lv, float rv) 
{ 
	return lv > rv - float_epsilon && lv < rv + float_epsilon;
}

namespace engine
{
	static inline ImColor toImColor(const Color& color)
	{
		return ImColor{ color.r, color.g, color.b, color.a };
	}

	static inline ImVec2 RotateImVec2(const ImVec2& p, const ImVec2& c, float r)
	{
		Vec2 pp { p.x, p.y }, cc { c.x, c.y };
		Vec2 res = Geometry::RotatePoint(pp, cc, r);
		return ImVec2{res.x, res.y};
	}

	// 取矩形绕中心旋转后的四个角：左上、右上、右下、左下
	static inline void MakeRotatedCorners(const Rect& rect, float radian, ImVec2 out[4])
	{
		ImVec2 center = { rect.x + rect.w * 0.5f, rect.y + rect.h * 0.5f };
		const ImVec2 corners[4] = {
			{ rect.x,           rect.y           },
			{ rect.x + rect.w,  rect.y           },
			{ rect.x + rect.w,  rect.y + rect.h  },
			{ rect.x,           rect.y + rect.h  }
		};

		for (int i = 0; i < 4; ++i)
		{
			out[i] = RotateImVec2(corners[i], center, radian);
		}
	}

	ImPainter::ImPainter(Application& app) : IPainter(app)
	{
	}

	ImPainter::~ImPainter()
	{
	}

	void ImPainter::init()
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();

		auto window = _application.window().getSdlWindow();
		auto renderer = _application.renderer().getSdlRenderer();

		// 初始化 ImGui 的 SDL3 和 SDL_Renderer3 后端
		ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
		ImGui_ImplSDLRenderer3_Init(renderer);

		initDefaultFont("fonts/msyh.ttf", 20);
	}

	void ImPainter::quit()
	{
		ImGui_ImplSDLRenderer3_Shutdown();
		ImGui_ImplSDL3_Shutdown();

		ImGui::DestroyContext();
	}

	void ImPainter::preFrame()
	{
		_textureBlendStates.clear();
		ImGui_ImplSDLRenderer3_NewFrame();
		ImGui_ImplSDL3_NewFrame();
		ImGui::NewFrame();
	}

	void ImPainter::postFrame()
	{
		ImGui::Render();
		ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), _application.renderer().getSdlRenderer());
	}

	void ImPainter::setClearColor(const Color& color)
	{
		_application.renderer().setDrawColor(color);
	}

	void ImPainter::pushClipRect(const Rect& rect)
	{
		ImVec2 pmin{ rect.x, rect.y }, pmax{rect.x+rect.w, rect.y+rect.h};
		ImGui::GetBackgroundDrawList()->PushClipRect(pmin, pmax);
	}
	
	void ImPainter::popClipRect()
	{
		ImGui::GetBackgroundDrawList()->PopClipRect();
	}

	void ImPainter::fillRect(const Color& color, const Rect& rect, float round, float radian)
	{
		if (!float_euqal(radian, 0.0f))
		{
			// 旋转时放弃圆角
			ImVec2 p[4];
			MakeRotatedCorners(rect, radian, p);
			ImGui::GetBackgroundDrawList()->AddQuadFilled(p[0], p[1], p[2], p[3], toImColor(color));
			return;
		}

		ImVec2 pmin = {rect.x, rect.y};
		ImVec2 pmax = {rect.x+rect.w, rect.y+rect.h};
		ImGui::GetBackgroundDrawList()->AddRectFilled(pmin, pmax, toImColor(color), round, ImDrawFlags_RoundCornersAll);
	}

	void ImPainter::drawRect(const Color& color, const Rect& rect, float round, float thickness, float radian)
	{
		if (!float_euqal(radian, 0.0f))
		{
			// 旋转时放弃圆角
			ImVec2 p[4];
			MakeRotatedCorners(rect, radian, p);
			ImGui::GetBackgroundDrawList()->AddPolyline(p, 4, toImColor(color), ImDrawFlags_Closed, thickness);
			return;
		}

		ImVec2 pmin = { rect.x, rect.y };
		ImVec2 pmax = { rect.x + rect.w, rect.y + rect.h };
		ImGui::GetBackgroundDrawList()->AddRect(pmin, pmax, toImColor(color), round, ImDrawFlags_RoundCornersAll, thickness);
	}

	void ImPainter::drawTriangle(const Color& color, const Vec2& p1, const Vec2& p2, const Vec2& p3, float thickness)
	{
		ImVec2 v1{p1.x, p1.y}, v2{p2.x, p2.y}, v3{p3.x, p3.y};
		ImGui::GetBackgroundDrawList()->AddTriangle(v1, v2, v3, toImColor(color), thickness);
	}

	void ImPainter::fillTriangle(const Color& color, const Vec2& p1, const Vec2& p2, const Vec2& p3)
	{
		ImVec2 v1{ p1.x, p1.y }, v2{ p2.x, p2.y }, v3{ p3.x, p3.y };
		ImGui::GetBackgroundDrawList()->AddTriangleFilled(v1, v2, v3, toImColor(color));
	}

	void ImPainter::drawLine(const Color& color, const Vec2& beginPos, const Vec2& endPos, float thickness)
	{
		ImVec2 p1{beginPos.x, beginPos.y}, p2{endPos.x, endPos.y};
		ImGui::GetBackgroundDrawList()->AddLine(p1, p2, toImColor(color), thickness);
	}

	void ImPainter::drawLines(const Color& color, const Vec2* points, int point_count, bool closed, float thickness)
	{
		auto flag = closed ? ImDrawFlags_Closed : ImDrawFlags_None;
		ImGui::GetBackgroundDrawList()->AddPolyline((ImVec2*)points, point_count, toImColor(color), flag, thickness);
	}

	void ImPainter::drawText(const std::string& text, Font* font, const Vec2& pos, const Color& color, float wrap_width)
	{
		fail_return(font);
		ImGui::GetBackgroundDrawList()->AddText(font->imFont, (float)font->size, {pos.x, pos.y}, toImColor(color), text.c_str(), (const char*)0, wrap_width);
	}

	void ImPainter::drawTexTile(TexTile* pTexTile, const Rect& dst, float radian, float round, const Color& color)
	{
		fail_return(pTexTile);

		if(float_euqal(radian, 0.0f))
		{
			drawTexture(pTexTile->texture(), pTexTile->rect(), dst, round, color);
		}
		else
		{
			drawRotateTexTile(pTexTile, dst, radian, color);
		}
	}

	void ImPainter::drawRotateTexTile(TexTile* pTexTile, const Rect& rect, float radian, const Color& color)
	{
		fail_return(pTexTile);

		Vec2 dstpos = rect.pos();
		Vec2 dstsz = rect.size();
		Vec2 dstc = dstpos + dstsz * pTexTile->center();
		ImVec2 center = { dstc.x, dstc.y };

		ImVec2 p[4];
		p[0] = {dstpos.x,           dstpos.y};
		p[1] = {dstpos.x + dstsz.x, dstpos.y};
		p[2] = {dstpos.x + dstsz.x, dstpos.y + dstsz.y};
		p[3] = {dstpos.x,           dstpos.y + dstsz.y};

		ImVec2 pp[4];
		for (int i = 0; i < 4; i++)
		{
			pp[i] = RotateImVec2(p[i], center, radian);
		}

		Vec2 srcpos = pTexTile->rect().pos();
		Vec2 srcsz = pTexTile->rect().size();
		Vec2 texSize = pTexTile->texture()->size();
		Rect uvrect = { srcpos / texSize, srcsz / texSize };

		auto uvlt = uvrect.pos();
		auto uvrb = uvrect.pos() + uvrect.size();

		ImVec2 uv[4];
		uv[0] = { uvlt.x, uvlt.y };
		uv[1] = { uvrb.x, uvlt.y };
		uv[2] = { uvrb.x, uvrb.y };
		uv[3] = { uvlt.x, uvrb.y };

		// 绘制
		ImGui::GetBackgroundDrawList()->AddImageQuad(
			(void*)pTexTile->texture()->texture(),
			pp[0], pp[1], pp[2], pp[3], uv[0], uv[1], uv[2], uv[3],
			toImColor(color)
		);
	}

	void ImPainter::drawTexture(Texture* pTexture, const Rect& src, const Rect& dst, float round, const Color& color)
	{
		fail_return(pTexture);

		Vec2 srcSize = pTexture->size();
		Rect uv = { src.pos()/srcSize, src.size()/srcSize };

		Vec2 lt = dst.pos();
		Vec2 rb = dst.pos() + dst.size();

		ImVec2 dst_min = { lt.x, lt.y };
		ImVec2 dst_max = { rb.x, rb.y };

		lt = uv.pos();
		rb = uv.pos() + uv.size();

		ImVec2 uv_min = { lt.x, lt.y };
		ImVec2 uv_max = { rb.x, rb.y };

		ImGui::GetBackgroundDrawList()->AddImageRounded(
			(void*)pTexture->texture(),
			dst_min, dst_max, uv_min, uv_max,
			toImColor(color), round, ImDrawFlags_RoundCornersAll);
	}

	void ImPainter::drawTextureUV(Texture* pTexture, const Rect& uv, const Rect& dst, float round, const Color& color)
	{
		fail_return(pTexture);

		Vec2 lt = dst.pos();
		Vec2 rb = dst.pos() + dst.size();

		ImVec2 dst_min = {lt.x, lt.y};
		ImVec2 dst_max = {rb.x, rb.y};

		lt = uv.pos();
		rb = uv.pos() + uv.size();

		ImVec2 uv_min = { lt.x, lt.y };
		ImVec2 uv_max = { rb.x, rb.y };

		ImGui::GetBackgroundDrawList()->AddImageRounded(
			(void*)pTexture->texture(), 
			dst_min, dst_max, uv_min, uv_max, 
			toImColor(color), round, ImDrawFlags_RoundCornersAll);
	}

	void ImPainter::drawCircle(const Color& color, const Vec2& center, float radius, int segments, float thickness)
	{
		ImGui::GetBackgroundDrawList()->AddCircle({center.x, center.y}, radius, toImColor(color), segments, thickness);
	}

	void ImPainter::fillCircle(const Color& color, const Vec2& center, float radius, int segments)
	{
		ImGui::GetBackgroundDrawList()->AddCircleFilled({center.x, center.y}, radius, toImColor(color), segments);
	}

	void ImPainter::initDefaultFont(const std::string& fontName, int fontSize)
	{
		auto fontPath = _application.resPath() / fontName;
		if (!std::filesystem::exists(fontPath))
		{
			LogError("font file({}) NOT found.", fontPath.string());
			return;
		}

		auto& io = ImGui::GetIO();
		auto fonts = ImGui::GetIO().Fonts;
		auto font = fonts->AddFontFromFileTTF(fontPath.string().c_str(), (float)fontSize, nullptr, fonts->GetGlyphRangesChineseFull());
		if (!font)
		{
			LogError("load font {} failed. use default.", fontPath.string());
			io.Fonts->AddFontDefault();
		}
	}

	void ImPainter::drawLightning(const Color& color, const Vec2& beginPos, const Vec2& endPos, float displace, float min_displace, float thickness)
	{
		//使用中点位移算法递归绘制闪电
		if (displace < min_displace) // 终止条件：位移量足够小
		{
			drawLine(color, beginPos, endPos, thickness);
		}
		else
		{
			// 计算中点
			Vec2 mid = (beginPos + endPos) / 2.0f;
			mid.x += (utility::rand_0_1() - 0.5f) * displace;
			mid.y += (utility::rand_0_1() - 0.5f) * displace;

			//# 递归处理两个子线段
			drawLightning(color, beginPos, mid, displace / 2, min_displace, thickness);
			drawLightning(color, mid, endPos, displace / 2, min_displace, thickness);
		}
	}

	void ImPainter::makeLightningData(std::vector<Vec2>& data, const Vec2& beginPos, const Vec2& endPos, float displace, float min_displace)
	{
		//使用中点位移算法递归绘制闪电
		if (displace < min_displace) // 终止条件：位移量足够小
		{
			data.push_back(beginPos);
			data.push_back(endPos);
		}
		else
		{
			// 计算中点
			Vec2 mid = (beginPos + endPos) / 2.0f;
			mid.x += (utility::rand_0_1() - 0.5f) * displace;
			mid.y += (utility::rand_0_1() - 0.5f) * displace;

			//# 递归处理两个子线段
			makeLightningData(data, beginPos, mid, displace / 2, min_displace);
			makeLightningData(data, mid, endPos, displace / 2, min_displace);
		}
	}

	void ImPainter::drawLightningData(const Color& color, const Vec2& pos, const std::vector<Vec2>& data, float thickness)
	{
		assert(data.size() % 2 == 0);

		for (int i = 0; i < data.size(); i += 2)
		{
			auto& begPos = data.at(i);
			auto& endPos = data.at(i+1);
			drawLine(color, begPos + pos, endPos + pos, thickness);
		}
	}

	void ImPainter::applyTextureBlendCallback(const ImDrawList*, const ImDrawCmd* cmd)
	{
		auto* state = static_cast<TextureBlendState*>(cmd->UserCallbackData);
		if (state && state->renderer)
		{
			state->renderer->setTextureBlendMode(state->texture, state->blendMode);
		}
	}

	void ImPainter::drawGeometry(Texture* texture, const Vertex* vertices, int vertices_count,
		const int* indices, int indices_count, const Vec2& pos, float scale, BlendMode blendMode)
	{
		bool has_indices = (indices != nullptr && indices_count > 0);
		indices_count = has_indices ? indices_count : vertices_count;

		ImDrawList* drawList = ImGui::GetBackgroundDrawList();

		BlendMode oldBlendMode = BlendMode::Blend;
		if (texture) 
		{
			auto& renderer = _application.renderer();
			// ImGui 的 SDLRenderer 后端在稍后提交 draw list，用 callback 保证提交到这一批次时才切换混合模式。
			oldBlendMode = renderer.getTextureBlendMode(texture);
			auto& blendState = _textureBlendStates.emplace_back();
			blendState.renderer = &renderer;
			blendState.texture = texture;
			blendState.blendMode = blendMode;
			drawList->AddCallback(applyTextureBlendCallback, &blendState);
			drawList->PushTextureID((void*)texture->texture());
		}

		unsigned int base_idx = drawList->_VtxCurrentIdx;
		drawList->PrimReserve(indices_count, vertices_count);

		for (int i = 0; i < vertices_count; i++)
		{
			auto pt = ImVec2{ pos.x + vertices[i].position.x * scale, pos.y + vertices[i].position.y * scale };
			auto uv = ImVec2{ vertices[i].tex_coord.x, vertices[i].tex_coord.y };
			auto cl = ImColor{ vertices[i].color.r, vertices[i].color.g, vertices[i].color.b, vertices[i].color.a };

			if (has_indices)
			{
				drawList->PrimWriteVtx(pt, uv, cl);
			}
			else
			{
				drawList->PrimVtx(pt, uv, cl);
			}
		}

		if (has_indices)
		{
			for (int i = 0; i < indices_count; i++)
			{
				drawList->PrimWriteIdx((ImDrawIdx)(base_idx + indices[i]));
			}
		}

		if (texture)
		{
			drawList->PopTextureID();
			auto& renderer = _application.renderer();
			auto& restoreState = _textureBlendStates.emplace_back();
			restoreState.renderer = &renderer;
			restoreState.texture = texture;
			restoreState.blendMode = oldBlendMode;
			drawList->AddCallback(applyTextureBlendCallback, &restoreState);
		}
	}
}
