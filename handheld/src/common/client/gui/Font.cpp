#include "Font.h"
#include "GuiComponent.h"

#include <glad/glad.h>
#include "stb_image.h"

Font::Font() {
	for (int i = 0; i < 256; ++i) {
		mCharWidths[i] = 6;
	}
	mCharWidths[' '] = 4;
}

bool Font::init(const std::string& texturePath) {
	std::string fullPath = GuiComponent::resolveAssetPath(texturePath);
	int w = 0, h = 0, channels = 0;
	stbi_set_flip_vertically_on_load(0);
	unsigned char* data = stbi_load(fullPath.c_str(), &w, &h, &channels, 4);
	if (!data) {
		fullPath = GuiComponent::resolveAssetPath("font/glyph_00.png");
		data = stbi_load(fullPath.c_str(), &w, &h, &channels, 4);
		if (!data) {
			return false;
		}
	}

	int cellW = w / 16;
	int cellH = h / 16;
	if (cellW > 0 && cellH > 0) {
		for (int c = 0; c < 256; ++c) {
			int col = c % 16;
			int row = c / 16;
			int maxX = 0;
			bool hasPixel = false;
			for (int px = 0; px < cellW; ++px) {
				for (int py = 0; py < cellH; ++py) {
					int imgX = col * cellW + px;
					int imgY = row * cellH + py;
					unsigned char alpha = data[(imgY * w + imgX) * 4 + 3];
					if (alpha > 10) {
						hasPixel = true;
						if (px > maxX) maxX = px;
					}
				}
			}
			if (c == ' ') {
				mCharWidths[c] = 4;
			} else if (hasPixel) {
				mCharWidths[c] = (maxX + 1) * 8 / cellW + 1;
			} else {
				mCharWidths[c] = 4;
			}
		}
	}

	GLuint texId = 0;
	glGenTextures(1, &texId);
	glBindTexture(GL_TEXTURE_2D, texId);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
	stbi_image_free(data);

	mTextureId = texId;
	mInitialized = true;
	return true;
}

int Font::height() const {
	return 8;
}

int Font::charWidth(unsigned char c) const {
	return mCharWidths[c];
}

int Font::width(const std::string& text) const {
	int total = 0;
	for (size_t i = 0; i < text.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(text[i]);
		if (c == 0xC2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0xA7) {
			i += 2;
			continue;
		}
		if (c == 0xA7 && i + 1 < text.size()) {
			i += 1;
			continue;
		}
		total += mCharWidths[c];
	}
	return total;
}

void Font::draw(const std::string& text, int x, int y, uint32_t color, bool shadow) {
	if (!mInitialized || text.empty()) return;
	if ((color & 0xFC000000u) == 0) {
		color |= 0xFF000000u;
	}
	if (shadow) {
		renderInternal(text, x + 1, y + 1, color, true);
	}
	renderInternal(text, x, y, color, false);
}

void Font::drawShadow(const std::string& text, int x, int y, uint32_t color) {
	draw(text, x, y, color, true);
}

void Font::renderInternal(const std::string& text, int x, int y, uint32_t color, bool darken) {
	float a = ((color >> 24) & 0xFF) / 255.0f;
	float baseR = ((color >> 16) & 0xFF) / 255.0f;
	float baseG = ((color >> 8) & 0xFF) / 255.0f;
	float baseB = (color & 0xFF) / 255.0f;
	if (darken) {
		baseR *= 0.25f;
		baseG *= 0.25f;
		baseB *= 0.25f;
	}
	float r = baseR, g = baseG, b = baseB;

	static const uint32_t kMcColors[16] = {
		0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
		0xAA0000, 0xAA00AA, 0xFFAA00, 0xAAAAAA,
		0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
		0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
	};

	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glBindTexture(GL_TEXTURE_2D, mTextureId);
	glColor4f(r, g, b, a);

	float curX = static_cast<float>(x);
	float curY = static_cast<float>(y);

	glBegin(GL_QUADS);
	for (size_t i = 0; i < text.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(text[i]);
		unsigned char code = 0;
		bool isFmt = false;
		if (c == 0xC2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0xA7) {
			code = static_cast<unsigned char>(text[i + 2]);
			i += 2;
			isFmt = true;
		} else if (c == 0xA7 && i + 1 < text.size()) {
			code = static_cast<unsigned char>(text[i + 1]);
			i += 1;
			isFmt = true;
		}
		if (isFmt) {
			int ci = -1;
			if (code >= '0' && code <= '9') ci = code - '0';
			else if (code >= 'a' && code <= 'f') ci = 10 + (code - 'a');
			else if (code >= 'A' && code <= 'F') ci = 10 + (code - 'A');
			if (ci >= 0) {
				uint32_t rgb = kMcColors[ci];
				r = ((rgb >> 16) & 0xFF) / 255.0f;
				g = ((rgb >> 8) & 0xFF) / 255.0f;
				b = (rgb & 0xFF) / 255.0f;
				if (darken) { r *= 0.25f; g *= 0.25f; b *= 0.25f; }
				glColor4f(r, g, b, a);
			} else if (code == 'r' || code == 'R') {
				r = baseR; g = baseG; b = baseB;
				glColor4f(r, g, b, a);
			}
			continue;
		}

		int col = c % 16;
		int row = c / 16;
		float u0 = col / 16.0f;
		float v0 = row / 16.0f;
		float u1 = (col + 1) / 16.0f;
		float v1 = (row + 1) / 16.0f;

		glTexCoord2f(u0, v0); glVertex2f(curX, curY);
		glTexCoord2f(u0, v1); glVertex2f(curX, curY + 8.0f);
		glTexCoord2f(u1, v1); glVertex2f(curX + 8.0f, curY + 8.0f);
		glTexCoord2f(u1, v0); glVertex2f(curX + 8.0f, curY);

		curX += static_cast<float>(mCharWidths[c]);
	}
	glEnd();
}
