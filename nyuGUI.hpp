#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>

struct HexColor {
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;
    Uint8 a = 255;
};

inline HexColor fromHexRGB(uint32_t rgb, Uint8 alpha = 255) {
    return {
        static_cast<Uint8>((rgb >> 16) & 0xFF),
        static_cast<Uint8>((rgb >> 8) & 0xFF),
        static_cast<Uint8>(rgb & 0xFF),
        alpha
    };
}

inline HexColor fromHexRGBA(uint32_t rgba) {
    return {
        static_cast<Uint8>((rgba >> 24) & 0xFF),
        static_cast<Uint8>((rgba >> 16) & 0xFF),
        static_cast<Uint8>((rgba >> 8) & 0xFF),
        static_cast<Uint8>(rgba & 0xFF)
    };
}

inline HexColor hexToColor(uint32_t rgb, Uint8 alpha = 255) {
    return fromHexRGB(rgb, alpha);
}

struct Dim {
    float scale = 0.0f;
    int offset = 0;
};

class Widget;

struct WidgetConfig {
    Widget* parent = nullptr;
    Dim x{};
    Dim y{};
    Dim width{};
    Dim height{};
    HexColor bgColor{};
    int zIndex = 0;
    bool visible = true;
};

class Widget {
public:
    Dim x{};
    Dim y{};
    Dim width{};
    Dim height{};
    HexColor bgColor{};
    int zIndex = 0;
    bool visible = true;

    Widget* parent = nullptr;
    std::vector<Widget*> children;

    explicit Widget(const WidgetConfig& opts = {})
        : x(opts.x),
          y(opts.y),
          width(opts.width),
          height(opts.height),
          bgColor(opts.bgColor),
          zIndex(opts.zIndex),
          visible(opts.visible) {
        if (opts.parent) {
            setParent(opts.parent);
        }
    }

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;
    Widget(Widget&&) = delete;
    Widget& operator=(Widget&&) = delete;

    virtual ~Widget() {
        if (parent) {
            auto& siblings = parent->children;
            siblings.erase(
                std::remove(siblings.begin(), siblings.end(), this),
                siblings.end()
            );
        }

        for (Widget* child : children) {
            if (child && child->parent == this) {
                child->parent = nullptr;
            }
        }
        children.clear();
    }

    virtual std::array<int, 4> get_real_size() const {
        std::array<int, 4> p{0, 0, 0, 0};
        if (parent) {
            p = parent->get_real_size();
        }

        const int px = p[0];
        const int py = p[1];
        const int pw = p[2];
        const int ph = p[3];

        const int rx = px + static_cast<int>(pw * x.scale) + x.offset;
        const int ry = py + static_cast<int>(ph * y.scale) + y.offset;
        const int rw = static_cast<int>(pw * width.scale) + width.offset;
        const int rh = static_cast<int>(ph * height.scale) + height.offset;

        return {rx, ry, rw, rh};
    }

    Widget& setParent(Widget* newParent) {
        if (newParent == this || newParent == parent) {
            return *this;
        }

        for (Widget* ancestor = newParent; ancestor; ancestor = ancestor->parent) {
            if (ancestor == this) {
                std::cerr << "nyuGUI: refusing to create a widget parent cycle\n";
                return *this;
            }
        }

        if (parent) {
            auto& siblings = parent->children;
            siblings.erase(
                std::remove(siblings.begin(), siblings.end(), this),
                siblings.end()
            );
        }

        parent = newParent;
        if (parent) {
            parent->children.push_back(this);
        }
        return *this;
    }

    Widget& setX(Dim value) {
        x = value;
        return *this;
    }

    Widget& setY(Dim value) {
        y = value;
        return *this;
    }

    Widget& setWidth(Dim value) {
        width = value;
        return *this;
    }

    Widget& setHeight(Dim value) {
        height = value;
        return *this;
    }

    Widget& setPosition(Dim newX, Dim newY) {
        x = newX;
        y = newY;
        return *this;
    }

    Widget& setSize(Dim newWidth, Dim newHeight) {
        width = newWidth;
        height = newHeight;
        return *this;
    }

    Widget& setBackgroundColor(HexColor color) {
        bgColor = color;
        return *this;
    }

    Widget& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        bgColor = fromHexRGB(rgb, alpha);
        return *this;
    }

    Widget& setZIndex(int value) {
        zIndex = value;
        return *this;
    }

    Widget& setVisible(bool value) {
        visible = value;
        return *this;
    }

    Widget& bringToFront() {
        if (!parent) {
            return *this;
        }

        int maxZ = zIndex;
        bool needsRaise = false;

        for (const Widget* sibling : parent->children) {
            if (!sibling || sibling == this) {
                continue;
            }
            maxZ = std::max(maxZ, sibling->zIndex);
            if (sibling->zIndex >= zIndex) {
                needsRaise = true;
            }
        }

        if (needsRaise) {
            zIndex = maxZ + 1;
        }
        return *this;
    }

    Widget& sendToBack() {
        if (!parent) {
            return *this;
        }

        int minZ = zIndex;
        bool needsLower = false;

        for (const Widget* sibling : parent->children) {
            if (!sibling || sibling == this) {
                continue;
            }
            minZ = std::min(minZ, sibling->zIndex);
            if (sibling->zIndex <= zIndex) {
                needsLower = true;
            }
        }

        if (needsLower) {
            zIndex = minZ - 1;
        }
        return *this;
    }

    std::vector<Widget*> sortedChildren() const {
        std::vector<Widget*> ordered;
        ordered.reserve(children.size());

        for (Widget* child : children) {
            if (child && child->parent == this) {
                ordered.push_back(child);
            }
        }

        std::stable_sort(
            ordered.begin(),
            ordered.end(),
            [](const Widget* a, const Widget* b) {
                return a->zIndex < b->zIndex;
            }
        );
        return ordered;
    }

    bool containsPoint(int px, int py) const {
        if (!visible) {
            return false;
        }

        const auto r = get_real_size();
        return px >= r[0] && px < r[0] + r[2] &&
               py >= r[1] && py < r[1] + r[3];
    }

    Widget* hitTest(int px, int py) {
        if (!visible) {
            return nullptr;
        }

        auto ordered = sortedChildren();
        for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
            if (Widget* hit = (*it)->hitTest(px, py)) {
                return hit;
            }
        }

        return containsPoint(px, py) ? this : nullptr;
    }

    virtual void draw(SDL_Renderer* renderer) const {
        if (!renderer || !visible) {
            return;
        }

        const auto real = get_real_size();
        const SDL_FRect rect{
            static_cast<float>(real[0]),
            static_cast<float>(real[1]),
            static_cast<float>(real[2]),
            static_cast<float>(real[3])
        };

        SDL_SetRenderDrawColor(
            renderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a
        );
        SDL_RenderFillRect(renderer, &rect);

        for (const Widget* child : sortedChildren()) {
            child->draw(renderer);
        }
    }
};

enum class ScaleMode {
    Fit,
    Stretch,
    Crop
};

struct ImageLabelConfig {
    Widget* parent = nullptr;
    Dim x{};
    Dim y{};
    Dim width{};
    Dim height{};
    HexColor bgColor{};
    int zIndex = 0;
    bool visible = true;
    std::string image;
    ScaleMode scaleMode = ScaleMode::Fit;
};

class ImageLabel : public Widget {
private:
    mutable SDL_Texture* texture_ = nullptr;
    mutable bool ownsTexture_ = false;
    mutable int imageWidth_ = 0;
    mutable int imageHeight_ = 0;
    std::string imagePath_;

    void unloadTexture() {
        if (ownsTexture_ && texture_) {
            SDL_DestroyTexture(texture_);
        }

        texture_ = nullptr;
        ownsTexture_ = false;
        imageWidth_ = 0;
        imageHeight_ = 0;
    }

    bool loadTexture(SDL_Renderer* renderer) const {
        if (texture_ || imagePath_.empty() || !renderer) {
            return texture_ != nullptr;
        }

        SDL_Surface* surface = IMG_Load(imagePath_.c_str());

        if (!surface) {
            std::cerr << "nyuGUI: could not load image '" << imagePath_
                      << "': " << SDL_GetError() << '\n';
            return false;
        }

        SDL_Texture* replacement =
            SDL_CreateTextureFromSurface(renderer, surface);

        if (!replacement) {
            std::cerr << "nyuGUI: could not create image texture: "
                      << SDL_GetError() << '\n';
            SDL_DestroySurface(surface);
            return false;
        }

        imageWidth_ = surface->w;
        imageHeight_ = surface->h;

        SDL_DestroySurface(surface);

        texture_ = replacement;
        ownsTexture_ = true;

        return true;
    }

public:
    ScaleMode scaleMode = ScaleMode::Fit;

    explicit ImageLabel(const ImageLabelConfig& opts = {})
        : Widget(WidgetConfig{
              .parent = opts.parent,
              .x = opts.x,
              .y = opts.y,
              .width = opts.width,
              .height = opts.height,
              .bgColor = opts.bgColor,
              .zIndex = opts.zIndex,
              .visible = opts.visible
          }),
          imagePath_(opts.image),
          scaleMode(opts.scaleMode) {}

    ~ImageLabel() override {
        unloadTexture();
    }

    ImageLabel(const ImageLabel&) = delete;
    ImageLabel& operator=(const ImageLabel&) = delete;

    ImageLabel& setImage(std::string path) {
        unloadTexture();
        imagePath_ = std::move(path);
        return *this;
    }

    ImageLabel& setTexture(SDL_Texture* texture, int imageWidth, int imageHeight) {
        unloadTexture();
        imagePath_.clear();

        if (!texture || imageWidth <= 0 || imageHeight <= 0) {
            return *this;
        }

        texture_ = texture;
        imageWidth_ = imageWidth;
        imageHeight_ = imageHeight;
        ownsTexture_ = false;

        return *this;
    }

    ImageLabel& setScaleMode(ScaleMode mode) {
        scaleMode = mode;
        return *this;
    }

    ImageLabel& setScaleMode(const std::string& mode) {
        if (mode == "fit") {
            scaleMode = ScaleMode::Fit;
        } else if (mode == "stretch") {
            scaleMode = ScaleMode::Stretch;
        } else if (mode == "crop") {
            scaleMode = ScaleMode::Crop;
        } else {
            std::cerr << "nyuGUI: scale mode must be fit, stretch, or crop\n";
        }

        return *this;
    }

    ImageLabel& setParent(Widget* value) {
        Widget::setParent(value);
        return *this;
    }

    ImageLabel& setX(Dim value) {
        Widget::setX(value);
        return *this;
    }

    ImageLabel& setY(Dim value) {
        Widget::setY(value);
        return *this;
    }

    ImageLabel& setWidth(Dim value) {
        Widget::setWidth(value);
        return *this;
    }

    ImageLabel& setHeight(Dim value) {
        Widget::setHeight(value);
        return *this;
    }

    ImageLabel& setPosition(Dim newX, Dim newY) {
        Widget::setPosition(newX, newY);
        return *this;
    }

    ImageLabel& setSize(Dim newWidth, Dim newHeight) {
        Widget::setSize(newWidth, newHeight);
        return *this;
    }

    ImageLabel& setBackgroundColor(HexColor color) {
        Widget::setBackgroundColor(color);
        return *this;
    }

    ImageLabel& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        Widget::setBackgroundColor(rgb, alpha);
        return *this;
    }

    ImageLabel& setZIndex(int value) {
        Widget::setZIndex(value);
        return *this;
    }

    ImageLabel& setVisible(bool value) {
        Widget::setVisible(value);
        return *this;
    }

    ImageLabel& bringToFront() {
        Widget::bringToFront();
        return *this;
    }

    ImageLabel& sendToBack() {
        Widget::sendToBack();
        return *this;
    }

    void draw(SDL_Renderer* renderer) const override {
        if (!renderer || !visible) {
            return;
        }

        const auto real = get_real_size();

        const SDL_FRect destination{
            static_cast<float>(real[0]),
            static_cast<float>(real[1]),
            static_cast<float>(real[2]),
            static_cast<float>(real[3])
        };

        SDL_SetRenderDrawColor(
            renderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a
        );

        SDL_RenderFillRect(renderer, &destination);

        if (destination.w > 0 && destination.h > 0 &&
            loadTexture(renderer) &&
            imageWidth_ > 0 && imageHeight_ > 0) {

            SDL_FRect source{
                0.0f,
                0.0f,
                static_cast<float>(imageWidth_),
                static_cast<float>(imageHeight_)
            };

            SDL_FRect target = destination;

            if (scaleMode == ScaleMode::Fit) {
                const float scale = std::min(
                    destination.w / source.w,
                    destination.h / source.h
                );

                target.w = source.w * scale;
                target.h = source.h * scale;
                target.x += (destination.w - target.w) / 2.0f;
                target.y += (destination.h - target.h) / 2.0f;
            } else if (scaleMode == ScaleMode::Crop) {
                const float imageAspect = source.w / source.h;
                const float targetAspect = destination.w / destination.h;

                if (imageAspect > targetAspect) {
                    source.w = source.h * targetAspect;
                    source.x = (imageWidth_ - source.w) / 2.0f;
                } else {
                    source.h = source.w / targetAspect;
                    source.y = (imageHeight_ - source.h) / 2.0f;
                }
            }
<<<<<<< HEAD

            SDL_RenderTexture(renderer, texture_, &source, &target);
        }

        for (const Widget* child : sortedChildren()) {
            child->draw(renderer);
        }
    }
};

struct TextLabelConfig {
    Widget* parent = nullptr;
    Dim x{};
    Dim y{};
    Dim width{};
    Dim height{};
    HexColor bgColor{};
    int zIndex = 0;
    int fontSize = 16;
    bool visible = true;
    std::string text;
    std::string align = "center";
    TTF_Font* font = nullptr;
    HexColor textcolor = fromHexRGB(0xFFFFFF);
};

class TextLabel : public Widget {
private:
    std::string fontPath_ = "/usr/share/fonts/TTF/Hack-Regular.ttf";
    bool ownsFont_ = false;

    bool reloadFont() {
        if (fontPath_.empty() || fontSize <= 0) {
            return false;
        }

        TTF_Font* replacement =
            TTF_OpenFont(fontPath_.c_str(), static_cast<float>(fontSize));

        if (!replacement) {
            std::cerr << "nyuGUI: could not open font '" << fontPath_
                      << "': " << SDL_GetError() << '\n';
            return false;
        }

        if (ownsFont_ && font) {
            TTF_CloseFont(font);
        }

        font = replacement;
        ownsFont_ = true;
        return true;
    }

protected:
    virtual HexColor getDrawBackgroundColor() const {
        return bgColor;
    }

    virtual HexColor getDrawTextColor() const {
        return textcolor;
    }

    virtual std::string getDrawText() const {
        return text;
    }

public:
    std::string text;
    std::string align = "center";
    TTF_Font* font = nullptr;
    HexColor textcolor = fromHexRGB(0xFFFFFF);
    int fontSize = 16;

    explicit TextLabel(const TextLabelConfig& opts = {})
        : Widget(WidgetConfig{
              .parent = opts.parent,
              .x = opts.x,
              .y = opts.y,
              .width = opts.width,
              .height = opts.height,
              .bgColor = opts.bgColor,
              .zIndex = opts.zIndex,
              .visible = opts.visible
          }),
          text(opts.text),
          align(opts.align),
          font(opts.font),
          textcolor(opts.textcolor),
          fontSize(opts.fontSize) {
        if (font) {
            fontPath_.clear();
            ownsFont_ = false;
        } else {
            reloadFont();
        }

        if (align != "left" && align != "center" && align != "right") {
            align = "center";
        }
    }

    ~TextLabel() override {
        if (ownsFont_ && font) {
            TTF_CloseFont(font);
        }
        font = nullptr;
    }

    TextLabel& setText(std::string value) {
        text = std::move(value);
        return *this;
    }

    TextLabel& setAlign(std::string value) {
        if (value == "left" || value == "center" || value == "right") {
            align = std::move(value);
        } else {
            std::cerr << "nyuGUI: align must be left, center, or right\n";
        }
        return *this;
    }

    TextLabel& setTextColor(HexColor color) {
        textcolor = color;
        return *this;
    }

    TextLabel& setTextColor(uint32_t rgb, Uint8 alpha = 255) {
        textcolor = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextLabel& setFontSize(int value) {
        if (value <= 0) {
            std::cerr << "nyuGUI: font size must be greater than zero\n";
            return *this;
        }

        fontSize = value;
        if (!fontPath_.empty()) {
            reloadFont();
        } else {
            std::cerr << "nyuGUI: setFontSize cannot resize an externally "
                         "provided TTF_Font; use setFontFile instead\n";
        }
        return *this;
    }

    TextLabel& setFontFile(std::string path) {
        if (path.empty()) {
            std::cerr << "nyuGUI: font path cannot be empty\n";
            return *this;
        }

        std::string oldPath = fontPath_;
        fontPath_ = std::move(path);

        if (!reloadFont()) {
            fontPath_ = std::move(oldPath);
        }
        return *this;
    }

    TextLabel& setFont(TTF_Font* value) {
        if (ownsFont_ && font) {
            TTF_CloseFont(font);
        }

        font = value;
        ownsFont_ = false;
        fontPath_.clear();
        return *this;
    }

    TextLabel& setParent(Widget* value) {
        Widget::setParent(value);
        return *this;
    }

    TextLabel& setX(Dim value) {
        Widget::setX(value);
        return *this;
    }

    TextLabel& setY(Dim value) {
        Widget::setY(value);
        return *this;
    }

    TextLabel& setWidth(Dim value) {
        Widget::setWidth(value);
        return *this;
    }

    TextLabel& setHeight(Dim value) {
        Widget::setHeight(value);
        return *this;
    }

    TextLabel& setPosition(Dim newX, Dim newY) {
        Widget::setPosition(newX, newY);
        return *this;
    }

    TextLabel& setSize(Dim newWidth, Dim newHeight) {
        Widget::setSize(newWidth, newHeight);
        return *this;
    }

    TextLabel& setBackgroundColor(HexColor color) {
        Widget::setBackgroundColor(color);
        return *this;
    }

    TextLabel& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        Widget::setBackgroundColor(rgb, alpha);
        return *this;
    }

    TextLabel& setZIndex(int value) {
        Widget::setZIndex(value);
        return *this;
    }

    TextLabel& setVisible(bool value) {
        Widget::setVisible(value);
        return *this;
    }

    TextLabel& bringToFront() {
        Widget::bringToFront();
        return *this;
    }

    TextLabel& sendToBack() {
        Widget::sendToBack();
        return *this;
    }

    void draw(SDL_Renderer* renderer) const override {
        if (!renderer || !visible) {
            return;
        }

        const auto real = get_real_size();
        const float xPos = static_cast<float>(real[0]);
        const float yPos = static_cast<float>(real[1]);
        const float w = static_cast<float>(real[2]);
        const float h = static_cast<float>(real[3]);

        const SDL_FRect background{xPos, yPos, w, h};
        const HexColor drawColor = getDrawBackgroundColor();

        SDL_SetRenderDrawColor(
            renderer, drawColor.r, drawColor.g, drawColor.b, drawColor.a
        );
        SDL_RenderFillRect(renderer, &background);

        const std::string drawText = getDrawText();
        const HexColor drawTextColor = getDrawTextColor();

        if (font && !drawText.empty()) {
            const SDL_Color color{
                drawTextColor.r,
                drawTextColor.g,
                drawTextColor.b,
                drawTextColor.a
            };

            SDL_Surface* surface = TTF_RenderText_Blended(
                font,
                drawText.c_str(),
                drawText.size(),
                color
            );

            if (surface) {
                SDL_Texture* texture =
                    SDL_CreateTextureFromSurface(renderer, surface);

                if (texture) {
                    const float textW = static_cast<float>(surface->w);
                    const float textH = static_cast<float>(surface->h);

                    float textX = xPos;
                    if (align == "center") {
                        textX = xPos + (w - textW) / 2.0f;
                    } else if (align == "right") {
                        textX = xPos + w - textW;
                    }

                    const float textY = yPos + (h - textH) / 2.0f;
                    const SDL_FRect destination{textX, textY, textW, textH};

                    SDL_RenderTexture(renderer, texture, nullptr, &destination);
                    SDL_DestroyTexture(texture);
                }

                SDL_DestroySurface(surface);
            }
        }

        for (const Widget* child : sortedChildren()) {
            child->draw(renderer);
        }
    }
};

class TextButton : public TextLabel {
private:
    HexColor normalColor_ = fromHexRGB(0x0078D7);
    HexColor hoverColor_ = fromHexRGB(0x008CF0);
    HexColor pressedColor_ = fromHexRGB(0x005AAA);

    bool hovered_ = false;
    bool pressed_ = false;

    std::function<void()> onClick_;

protected:
    HexColor getDrawBackgroundColor() const override {
        if (pressed_) return pressedColor_;
        if (hovered_) return hoverColor_;
        return normalColor_;
    }

public:
    TextButton() = default;

    TextButton& setOnClick(std::function<void()> callback) {
        onClick_ = std::move(callback);
        return *this;
    }

    void click() {
        if (onClick_) {
            onClick_();
        }
    }

    TextButton& setNormalColor(HexColor color) {
        normalColor_ = color;
        return *this;
    }

    TextButton& setNormalColor(uint32_t rgb, Uint8 alpha = 255) {
        normalColor_ = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextButton& setHoverColor(HexColor color) {
        hoverColor_ = color;
        return *this;
    }

    TextButton& setHoverColor(uint32_t rgb, Uint8 alpha = 255) {
        hoverColor_ = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextButton& setPressedColor(HexColor color) {
        pressedColor_ = color;
        return *this;
    }

    TextButton& setPressedColor(uint32_t rgb, Uint8 alpha = 255) {
        pressedColor_ = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextButton& setHovered(bool value) {
        hovered_ = value;
        return *this;
    }

    TextButton& setPressed(bool value) {
        pressed_ = value;
        return *this;
    }

    TextButton& setText(std::string value) {
        TextLabel::setText(std::move(value));
        return *this;
    }

    TextButton& setAlign(std::string value) {
        TextLabel::setAlign(std::move(value));
        return *this;
    }

    TextButton& setTextColor(HexColor color) {
        TextLabel::setTextColor(color);
        return *this;
    }

    TextButton& setTextColor(uint32_t rgb, Uint8 alpha = 255) {
        TextLabel::setTextColor(rgb, alpha);
        return *this;
    }

    TextButton& setFontSize(int value) {
        TextLabel::setFontSize(value);
        return *this;
    }

    TextButton& setFontFile(std::string path) {
        TextLabel::setFontFile(std::move(path));
        return *this;
    }

    TextButton& setFont(TTF_Font* value) {
        TextLabel::setFont(value);
        return *this;
    }

    TextButton& setParent(Widget* value) {
        TextLabel::setParent(value);
        return *this;
    }

    TextButton& setX(Dim value) {
        TextLabel::setX(value);
        return *this;
    }

    TextButton& setY(Dim value) {
        TextLabel::setY(value);
        return *this;
    }

    TextButton& setWidth(Dim value) {
        TextLabel::setWidth(value);
        return *this;
    }

    TextButton& setHeight(Dim value) {
        TextLabel::setHeight(value);
        return *this;
    }

    TextButton& setPosition(Dim newX, Dim newY) {
        TextLabel::setPosition(newX, newY);
        return *this;
    }

    TextButton& setSize(Dim newWidth, Dim newHeight) {
        TextLabel::setSize(newWidth, newHeight);
        return *this;
    }

    TextButton& setBackgroundColor(HexColor color) {
        TextLabel::setBackgroundColor(color);
        return *this;
    }

    TextButton& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        TextLabel::setBackgroundColor(rgb, alpha);
        return *this;
    }

    TextButton& setZIndex(int value) {
        TextLabel::setZIndex(value);
        return *this;
    }

    TextButton& setVisible(bool value) {
        TextLabel::setVisible(value);
        return *this;
    }

    TextButton& bringToFront() {
        TextLabel::bringToFront();
        return *this;
    }

    TextButton& sendToBack() {
        TextLabel::sendToBack();
        return *this;
    }
};

struct TextInputConfig {
    Widget* parent = nullptr;
    Dim x{};
    Dim y{};
    Dim width{};
    Dim height{};
    HexColor bgColor{};
    int zIndex = 0;
    int fontSize = 16;
    bool visible = true;
    std::string text;
    TTF_Font* font = nullptr;
    HexColor textcolor = fromHexRGB(0xFFFFFF);

    std::string placeholder;
    HexColor placeholderColor = fromHexRGB(0x888888);

    HexColor focusedBgColor = fromHexRGB(0x252525);
    HexColor hoverBgColor = fromHexRGB(0x202020);

    HexColor borderColor = fromHexRGB(0x555555);
    HexColor focusedBorderColor = fromHexRGB(0x0078D7);
    HexColor cursorColor = fromHexRGB(0xFFFFFF);

    int padding = 6;
    std::size_t maxLength = 0;
    bool password = false;

    std::function<void(const std::string&)> onTextChanged;
    std::function<void(const std::string&)> onSubmit;
};

class TextInput : public TextLabel {
private:
    std::string placeholder_;
    HexColor placeholderColor_;

    HexColor focusedBgColor_;
    HexColor hoverBgColor_;
    HexColor borderColor_;
    HexColor focusedBorderColor_;
    HexColor cursorColor_;

    int padding_;
    std::size_t maxLength_;
    bool password_;

    bool focused_ = false;
    bool hovered_ = false;

    std::size_t cursorPosition_ = 0;

    mutable int scrollX_ = 0;
    mutable Uint64 lastCursorBlink_ = 0;
    mutable bool cursorVisible_ = true;

    std::function<void(const std::string&)> onTextChanged_;
    std::function<void(const std::string&)> onSubmit_;


    static std::size_t nextCharacter(const std::string& value, std::size_t position) {
        if (position >= value.size()) return value.size();
        ++position;
        while (position < value.size() &&
               (static_cast<unsigned char>(value[position]) & 0xC0) == 0x80) {
            ++position;
        }
        return position;
    }

    static std::size_t previousCharacter(const std::string& value, std::size_t position) {
        if (position == 0) return 0;
        --position;
        while (position > 0 &&
               (static_cast<unsigned char>(value[position]) & 0xC0) == 0x80) {
            --position;
        }
        return position;
    }

    static std::size_t countCharacters(const std::string& value) {
        std::size_t count = 0;
        for (unsigned char c : value) {
            if ((c & 0xC0) != 0x80) ++count;
        }
        return count;
    }


    void notifyChanged() {
        if (onTextChanged_) onTextChanged_(text);
    }

    void resetCursorBlink() {
        cursorVisible_ = true;
        lastCursorBlink_ = SDL_GetTicks();
    }


    std::string displayString(const std::string& raw) const {
        if (!password_) return raw;
        return std::string(countCharacters(raw), '*');
    }

    int measure(const std::string& value) const {
        if (!font || value.empty()) return 0;
        int w = 0, h = 0;
        TTF_GetStringSize(font, value.c_str(), value.size(), &w, &h);
        return w;
    }

    void insertText(std::string input) {

        input.erase(
            std::remove_if(input.begin(), input.end(),
                [](unsigned char c) { return c < 0x20 || c == 0x7F; }),
            input.end()
        );
        if (input.empty()) return;

        if (maxLength_ > 0) {
            const std::size_t current = countCharacters(text);
            if (current >= maxLength_) return;

            const std::size_t allowed = maxLength_ - current;
            std::size_t bytePos = 0;
            std::size_t chars = 0;
            while (bytePos < input.size() && chars < allowed) {
                bytePos = nextCharacter(input, bytePos);
                ++chars;
            }
            input.resize(bytePos);
        }

        text.insert(cursorPosition_, input);
        cursorPosition_ += input.size();
        resetCursorBlink();
        notifyChanged();
    }

protected:
    HexColor getDrawBackgroundColor() const override {
        if (focused_) return focusedBgColor_;
        if (hovered_) return hoverBgColor_;
        return bgColor;
    }

public:
    explicit TextInput(const TextInputConfig& opts = {})
        : TextLabel(TextLabelConfig{
              .parent = opts.parent,
              .x = opts.x,
              .y = opts.y,
              .width = opts.width,
              .height = opts.height,
              .bgColor = opts.bgColor,
              .zIndex = opts.zIndex,
              .fontSize = opts.fontSize,
              .visible = opts.visible,
              .text = opts.text,
              .align = "left",
              .font = opts.font,
              .textcolor = opts.textcolor
          }),
          placeholder_(opts.placeholder),
          placeholderColor_(opts.placeholderColor),
          focusedBgColor_(opts.focusedBgColor),
          hoverBgColor_(opts.hoverBgColor),
          borderColor_(opts.borderColor),
          focusedBorderColor_(opts.focusedBorderColor),
          cursorColor_(opts.cursorColor),
          padding_(opts.padding),
          maxLength_(opts.maxLength),
          password_(opts.password),
          onTextChanged_(opts.onTextChanged),
          onSubmit_(opts.onSubmit) {
        cursorPosition_ = text.size();
        align = "left";
    }


    TextInput& setText(std::string value) {
        text = std::move(value);
        cursorPosition_ = text.size();
        scrollX_ = 0;
        resetCursorBlink();
        notifyChanged();
        return *this;
    }

    const std::string& getText() const { return text; }

    TextInput& setPlaceholder(std::string value) { placeholder_ = std::move(value); return *this; }
    TextInput& setPlaceholderColor(HexColor c) { placeholderColor_ = c; return *this; }
    TextInput& setFocusedBackgroundColor(HexColor c) { focusedBgColor_ = c; return *this; }
    TextInput& setHoverBackgroundColor(HexColor c) { hoverBgColor_ = c; return *this; }
    TextInput& setBorderColor(HexColor c) { borderColor_ = c; return *this; }
    TextInput& setFocusedBorderColor(HexColor c) { focusedBorderColor_ = c; return *this; }
    TextInput& setCursorColor(HexColor c) { cursorColor_ = c; return *this; }
    TextInput& setPadding(int value) { padding_ = std::max(0, value); return *this; }
    TextInput& setPassword(bool value) { password_ = value; return *this; }

    TextInput& setMaxLength(std::size_t value) {
        maxLength_ = value;
        return *this;
    }

    TextInput& setOnTextChanged(std::function<void(const std::string&)> cb) {
        onTextChanged_ = std::move(cb);
        return *this;
    }

    TextInput& setOnSubmit(std::function<void(const std::string&)> cb) {
        onSubmit_ = std::move(cb);
        return *this;
    }

    TextInput& setFocused(bool value) {
        if (focused_ == value) return *this;
        focused_ = value;
        resetCursorBlink();
        return *this;
    }

    TextInput& setHovered(bool value) {
        hovered_ = value;
        return *this;
    }

    bool isFocused() const { return focused_; }


    TextInput& setParent(Widget* v) { TextLabel::setParent(v); return *this; }
    TextInput& setX(Dim v) { TextLabel::setX(v); return *this; }
    TextInput& setY(Dim v) { TextLabel::setY(v); return *this; }
    TextInput& setWidth(Dim v) { TextLabel::setWidth(v); return *this; }
    TextInput& setHeight(Dim v) { TextLabel::setHeight(v); return *this; }
    TextInput& setPosition(Dim x_, Dim y_) { TextLabel::setPosition(x_, y_); return *this; }
    TextInput& setSize(Dim w, Dim h) { TextLabel::setSize(w, h); return *this; }
    TextInput& setBackgroundColor(HexColor c) { TextLabel::setBackgroundColor(c); return *this; }
    TextInput& setBackgroundColor(uint32_t rgb, Uint8 a = 255) { TextLabel::setBackgroundColor(rgb, a); return *this; }
    TextInput& setTextColor(HexColor c) { TextLabel::setTextColor(c); return *this; }
    TextInput& setTextColor(uint32_t rgb, Uint8 a = 255) { TextLabel::setTextColor(rgb, a); return *this; }
    TextInput& setFontSize(int v) { TextLabel::setFontSize(v); return *this; }
    TextInput& setFontFile(std::string p) { TextLabel::setFontFile(std::move(p)); return *this; }
    TextInput& setFont(TTF_Font* f) { TextLabel::setFont(f); return *this; }
    TextInput& setZIndex(int v) { TextLabel::setZIndex(v); return *this; }
    TextInput& setVisible(bool v) { TextLabel::setVisible(v); return *this; }
    TextInput& bringToFront() { TextLabel::bringToFront(); return *this; }
    TextInput& sendToBack() { TextLabel::sendToBack(); return *this; }



    void handleMouseDown(float mouseX) {
        if (!font) return;

        const auto real = get_real_size();
        const int local = static_cast<int>(mouseX) - real[0] - padding_ + scrollX_;

        std::size_t best = 0;
        int bestDistance = std::abs(local);

        std::size_t pos = 0;
        while (pos < text.size()) {
            pos = nextCharacter(text, pos);
            const int w = measure(displayString(text.substr(0, pos)));
            const int distance = std::abs(local - w);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = pos;
            }
        }

        cursorPosition_ = best;
        resetCursorBlink();
    }

    void handleEvent(const SDL_Event& event) {
        if (!focused_) return;

        if (event.type == SDL_EVENT_TEXT_INPUT) {
            insertText(event.text.text);
            return;
        }

        if (event.type != SDL_EVENT_KEY_DOWN) return;

        const bool ctrl = (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;

        if (ctrl && event.key.key == SDLK_V) {
            if (SDL_HasClipboardText()) {
                char* clip = SDL_GetClipboardText();
                if (clip) {
                    insertText(clip);
                    SDL_free(clip);
                }
            }
            return;
        }

        switch (event.key.key) {
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                if (!event.key.repeat && onSubmit_) onSubmit_(text);
                break;

            case SDLK_LEFT:
                cursorPosition_ = previousCharacter(text, cursorPosition_);
                resetCursorBlink();
                break;

            case SDLK_RIGHT:
                cursorPosition_ = nextCharacter(text, cursorPosition_);
                resetCursorBlink();
                break;

            case SDLK_HOME:
                cursorPosition_ = 0;
                resetCursorBlink();
                break;

            case SDLK_END:
                cursorPosition_ = text.size();
                resetCursorBlink();
                break;

            case SDLK_BACKSPACE:
                if (cursorPosition_ > 0) {
                    const std::size_t previous = previousCharacter(text, cursorPosition_);
                    text.erase(previous, cursorPosition_ - previous);
                    cursorPosition_ = previous;
                    resetCursorBlink();
                    notifyChanged();
                }
                break;

            case SDLK_DELETE:
                if (cursorPosition_ < text.size()) {
                    const std::size_t next = nextCharacter(text, cursorPosition_);
                    text.erase(cursorPosition_, next - cursorPosition_);
                    resetCursorBlink();
                    notifyChanged();
                }
                break;

            default:
                break;
        }
    }


    void draw(SDL_Renderer* renderer) const override {
        if (!renderer || !visible) return;

        const auto real = get_real_size();
        const SDL_FRect box{
            static_cast<float>(real[0]), static_cast<float>(real[1]),
            static_cast<float>(real[2]), static_cast<float>(real[3])
        };


        const HexColor bg = getDrawBackgroundColor();
        SDL_SetRenderDrawColor(renderer, bg.r, bg.g, bg.b, bg.a);
        SDL_RenderFillRect(renderer, &box);

        if (font) {
            const int innerW = std::max(0, real[2] - padding_ * 2);
            const int lineH = TTF_GetFontHeight(font);

            const bool showPlaceholder =
                text.empty() && !focused_ && !placeholder_.empty();

            const std::string shown = showPlaceholder
                ? placeholder_
                : displayString(text);


            if (showPlaceholder) {
                scrollX_ = 0;
            } else {
                const int fullW = measure(shown);
                const int cursorPx =
                    measure(displayString(text.substr(0, cursorPosition_)));

                const int maxScroll = std::max(0, fullW - innerW + 1);
                scrollX_ = std::min(scrollX_, maxScroll);

                if (cursorPx - scrollX_ > innerW) scrollX_ = cursorPx - innerW;
                if (cursorPx - scrollX_ < 0) scrollX_ = cursorPx;
                scrollX_ = std::max(0, scrollX_);
            }

            const SDL_Rect clip{
                real[0] + padding_, real[1],
                innerW + 1, real[3]
            };
            SDL_SetRenderClipRect(renderer, &clip);


            if (!shown.empty()) {
                const HexColor tc = showPlaceholder ? placeholderColor_ : textcolor;
                const SDL_Color color{tc.r, tc.g, tc.b, tc.a};

                SDL_Surface* surface =
                    TTF_RenderText_Blended(font, shown.c_str(), shown.size(), color);

                if (surface) {
                    SDL_Texture* texture =
                        SDL_CreateTextureFromSurface(renderer, surface);

                    if (texture) {
                        const SDL_FRect dest{
                            static_cast<float>(real[0] + padding_ - scrollX_),
                            static_cast<float>(real[1]) +
                                (static_cast<float>(real[3]) - surface->h) / 2.0f,
                            static_cast<float>(surface->w),
                            static_cast<float>(surface->h)
                        };
                        SDL_RenderTexture(renderer, texture, nullptr, &dest);
                        SDL_DestroyTexture(texture);
                    }
                    SDL_DestroySurface(surface);
                }
            }

            if (focused_) {
                const Uint64 now = SDL_GetTicks();
                if (now - lastCursorBlink_ >= 500) {
                    cursorVisible_ = !cursorVisible_;
                    lastCursorBlink_ = now;
                }

                if (cursorVisible_) {
                    const int cursorPx =
                        measure(displayString(text.substr(0, cursorPosition_)));

                    const float cx =
                        static_cast<float>(real[0] + padding_ + cursorPx - scrollX_);
                    const float cy =
                        static_cast<float>(real[1] + (real[3] - lineH) / 2);

                    SDL_SetRenderDrawColor(renderer,
                        cursorColor_.r, cursorColor_.g, cursorColor_.b, cursorColor_.a);
                    SDL_RenderLine(renderer, cx, cy, cx, cy + static_cast<float>(lineH));
                }
            }

            SDL_SetRenderClipRect(renderer, nullptr);
        }

        const HexColor bc = focused_ ? focusedBorderColor_ : borderColor_;
        SDL_SetRenderDrawColor(renderer, bc.r, bc.g, bc.b, bc.a);
        SDL_RenderRect(renderer, &box);

        for (const Widget* child : sortedChildren()) {
            child->draw(renderer);
||||||| a6e95e8
=======

            SDL_RenderTexture(renderer, texture_, &source, &target);
        }

        for (const Widget* child : sortedChildren()) {
            child->draw(renderer);
        }
    }
};

struct TextLabelConfig {
    Widget* parent = nullptr;
    Dim x{};
    Dim y{};
    Dim width{};
    Dim height{};
    HexColor bgColor{};
    int zIndex = 0;
    int fontSize = 16;
    bool visible = true;
    std::string text;
    std::string align = "center";
    TTF_Font* font = nullptr;
    HexColor textcolor = fromHexRGB(0xFFFFFF);
};

class TextLabel : public Widget {
private:
    std::string fontPath_ = "/usr/share/fonts/TTF/Hack-Regular.ttf";
    bool ownsFont_ = false;

    bool reloadFont() {
        if (fontPath_.empty() || fontSize <= 0) {
            return false;
        }

        TTF_Font* replacement =
            TTF_OpenFont(fontPath_.c_str(), static_cast<float>(fontSize));

        if (!replacement) {
            std::cerr << "nyuGUI: could not open font '" << fontPath_
                      << "': " << SDL_GetError() << '\n';
            return false;
        }

        if (ownsFont_ && font) {
            TTF_CloseFont(font);
        }

        font = replacement;
        ownsFont_ = true;
        return true;
    }

protected:
    virtual HexColor getDrawBackgroundColor() const {
        return bgColor;
    }

    virtual HexColor getDrawTextColor() const {
        return textcolor;
    }

    virtual std::string getDrawText() const {
        return text;
    }

public:
    std::string text;
    std::string align = "center";
    TTF_Font* font = nullptr;
    HexColor textcolor = fromHexRGB(0xFFFFFF);
    int fontSize = 16;

    explicit TextLabel(const TextLabelConfig& opts = {})
        : Widget(WidgetConfig{
              .parent = opts.parent,
              .x = opts.x,
              .y = opts.y,
              .width = opts.width,
              .height = opts.height,
              .bgColor = opts.bgColor,
              .zIndex = opts.zIndex,
              .visible = opts.visible
          }),
          text(opts.text),
          align(opts.align),
          font(opts.font),
          textcolor(opts.textcolor),
          fontSize(opts.fontSize) {
        if (font) {
            fontPath_.clear();
            ownsFont_ = false;
        } else {
            reloadFont();
        }

        if (align != "left" && align != "center" && align != "right") {
            align = "center";
        }
    }

    ~TextLabel() override {
        if (ownsFont_ && font) {
            TTF_CloseFont(font);
        }
        font = nullptr;
    }

    TextLabel& setText(std::string value) {
        text = std::move(value);
        return *this;
    }

    TextLabel& setAlign(std::string value) {
        if (value == "left" || value == "center" || value == "right") {
            align = std::move(value);
        } else {
            std::cerr << "nyuGUI: align must be left, center, or right\n";
        }
        return *this;
    }

    TextLabel& setTextColor(HexColor color) {
        textcolor = color;
        return *this;
    }

    TextLabel& setTextColor(uint32_t rgb, Uint8 alpha = 255) {
        textcolor = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextLabel& setFontSize(int value) {
        if (value <= 0) {
            std::cerr << "nyuGUI: font size must be greater than zero\n";
            return *this;
        }

        fontSize = value;
        if (!fontPath_.empty()) {
            reloadFont();
        } else {
            std::cerr << "nyuGUI: setFontSize cannot resize an externally "
                         "provided TTF_Font; use setFontFile instead\n";
        }
        return *this;
    }

    TextLabel& setFontFile(std::string path) {
        if (path.empty()) {
            std::cerr << "nyuGUI: font path cannot be empty\n";
            return *this;
        }

        std::string oldPath = fontPath_;
        fontPath_ = std::move(path);

        if (!reloadFont()) {
            fontPath_ = std::move(oldPath);
        }
        return *this;
    }

    TextLabel& setFont(TTF_Font* value) {
        if (ownsFont_ && font) {
            TTF_CloseFont(font);
        }

        font = value;
        ownsFont_ = false;
        fontPath_.clear();
        return *this;
    }

    TextLabel& setParent(Widget* value) {
        Widget::setParent(value);
        return *this;
    }

    TextLabel& setX(Dim value) {
        Widget::setX(value);
        return *this;
    }

    TextLabel& setY(Dim value) {
        Widget::setY(value);
        return *this;
    }

    TextLabel& setWidth(Dim value) {
        Widget::setWidth(value);
        return *this;
    }

    TextLabel& setHeight(Dim value) {
        Widget::setHeight(value);
        return *this;
    }

    TextLabel& setPosition(Dim newX, Dim newY) {
        Widget::setPosition(newX, newY);
        return *this;
    }

    TextLabel& setSize(Dim newWidth, Dim newHeight) {
        Widget::setSize(newWidth, newHeight);
        return *this;
    }

    TextLabel& setBackgroundColor(HexColor color) {
        Widget::setBackgroundColor(color);
        return *this;
    }

    TextLabel& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        Widget::setBackgroundColor(rgb, alpha);
        return *this;
    }

    TextLabel& setZIndex(int value) {
        Widget::setZIndex(value);
        return *this;
    }

    TextLabel& setVisible(bool value) {
        Widget::setVisible(value);
        return *this;
    }

    TextLabel& bringToFront() {
        Widget::bringToFront();
        return *this;
    }

    TextLabel& sendToBack() {
        Widget::sendToBack();
        return *this;
    }

    void draw(SDL_Renderer* renderer) const override {
        if (!renderer || !visible) {
            return;
        }

        const auto real = get_real_size();
        const float xPos = static_cast<float>(real[0]);
        const float yPos = static_cast<float>(real[1]);
        const float w = static_cast<float>(real[2]);
        const float h = static_cast<float>(real[3]);

        const SDL_FRect background{xPos, yPos, w, h};
        const HexColor drawColor = getDrawBackgroundColor();

        SDL_SetRenderDrawColor(
            renderer, drawColor.r, drawColor.g, drawColor.b, drawColor.a
        );
        SDL_RenderFillRect(renderer, &background);

        const std::string drawText = getDrawText();
        const HexColor drawTextColor = getDrawTextColor();

        if (font && !drawText.empty()) {
            const SDL_Color color{
                drawTextColor.r,
                drawTextColor.g,
                drawTextColor.b,
                drawTextColor.a
            };

            SDL_Surface* surface = TTF_RenderText_Blended(
                font,
                drawText.c_str(),
                drawText.size(),
                color
            );

            if (surface) {
                SDL_Texture* texture =
                    SDL_CreateTextureFromSurface(renderer, surface);

                if (texture) {
                    const float textW = static_cast<float>(surface->w);
                    const float textH = static_cast<float>(surface->h);

                    float textX = xPos;
                    if (align == "center") {
                        textX = xPos + (w - textW) / 2.0f;
                    } else if (align == "right") {
                        textX = xPos + w - textW;
                    }

                    const float textY = yPos + (h - textH) / 2.0f;
                    const SDL_FRect destination{textX, textY, textW, textH};

                    SDL_RenderTexture(renderer, texture, nullptr, &destination);
                    SDL_DestroyTexture(texture);
                }

                SDL_DestroySurface(surface);
            }
        }

        for (const Widget* child : sortedChildren()) {
            child->draw(renderer);
        }
    }
};

class TextButton : public TextLabel {
private:
    HexColor normalColor_ = fromHexRGB(0x0078D7);
    HexColor hoverColor_ = fromHexRGB(0x008CF0);
    HexColor pressedColor_ = fromHexRGB(0x005AAA);

    bool hovered_ = false;
    bool pressed_ = false;

    std::function<void()> onClick_;

protected:
    HexColor getDrawBackgroundColor() const override {
        if (pressed_) return pressedColor_;
        if (hovered_) return hoverColor_;
        return normalColor_;
    }

public:
    TextButton() = default;

    TextButton& setOnClick(std::function<void()> callback) {
        onClick_ = std::move(callback);
        return *this;
    }

    void click() {
        if (onClick_) {
            onClick_();
        }
    }

    TextButton& setNormalColor(HexColor color) {
        normalColor_ = color;
        return *this;
    }

    TextButton& setNormalColor(uint32_t rgb, Uint8 alpha = 255) {
        normalColor_ = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextButton& setHoverColor(HexColor color) {
        hoverColor_ = color;
        return *this;
    }

    TextButton& setHoverColor(uint32_t rgb, Uint8 alpha = 255) {
        hoverColor_ = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextButton& setPressedColor(HexColor color) {
        pressedColor_ = color;
        return *this;
    }

    TextButton& setPressedColor(uint32_t rgb, Uint8 alpha = 255) {
        pressedColor_ = fromHexRGB(rgb, alpha);
        return *this;
    }

    TextButton& setHovered(bool value) {
        hovered_ = value;
        return *this;
    }

    TextButton& setPressed(bool value) {
        pressed_ = value;
        return *this;
    }

    TextButton& setText(std::string value) {
        TextLabel::setText(std::move(value));
        return *this;
    }

    TextButton& setAlign(std::string value) {
        TextLabel::setAlign(std::move(value));
        return *this;
    }

    TextButton& setTextColor(HexColor color) {
        TextLabel::setTextColor(color);
        return *this;
    }

    TextButton& setTextColor(uint32_t rgb, Uint8 alpha = 255) {
        TextLabel::setTextColor(rgb, alpha);
        return *this;
    }

    TextButton& setFontSize(int value) {
        TextLabel::setFontSize(value);
        return *this;
    }

    TextButton& setFontFile(std::string path) {
        TextLabel::setFontFile(std::move(path));
        return *this;
    }

    TextButton& setFont(TTF_Font* value) {
        TextLabel::setFont(value);
        return *this;
    }

    TextButton& setParent(Widget* value) {
        TextLabel::setParent(value);
        return *this;
    }

    TextButton& setX(Dim value) {
        TextLabel::setX(value);
        return *this;
    }

    TextButton& setY(Dim value) {
        TextLabel::setY(value);
        return *this;
    }

    TextButton& setWidth(Dim value) {
        TextLabel::setWidth(value);
        return *this;
    }

    TextButton& setHeight(Dim value) {
        TextLabel::setHeight(value);
        return *this;
    }

    TextButton& setPosition(Dim newX, Dim newY) {
        TextLabel::setPosition(newX, newY);
        return *this;
    }

    TextButton& setSize(Dim newWidth, Dim newHeight) {
        TextLabel::setSize(newWidth, newHeight);
        return *this;
    }

    TextButton& setBackgroundColor(HexColor color) {
        TextLabel::setBackgroundColor(color);
        return *this;
    }

    TextButton& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        TextLabel::setBackgroundColor(rgb, alpha);
        return *this;
    }

    TextButton& setZIndex(int value) {
        TextLabel::setZIndex(value);
        return *this;
    }

    TextButton& setVisible(bool value) {
        TextLabel::setVisible(value);
        return *this;
    }

    TextButton& bringToFront() {
        TextLabel::bringToFront();
        return *this;
    }

    TextButton& sendToBack() {
        TextLabel::sendToBack();
        return *this;
    }
};

struct TextInputConfig {
    Widget* parent = nullptr;
    Dim x{};
    Dim y{};
    Dim width{};
    Dim height{};
    HexColor bgColor{};
    int zIndex = 0;
    int fontSize = 16;
    bool visible = true;
    std::string text;
    TTF_Font* font = nullptr;
    HexColor textcolor = fromHexRGB(0xFFFFFF);

    std::string placeholder;
    HexColor placeholderColor = fromHexRGB(0x888888);

    HexColor focusedBgColor = fromHexRGB(0x252525);
    HexColor hoverBgColor = fromHexRGB(0x202020);

    HexColor borderColor = fromHexRGB(0x555555);
    HexColor focusedBorderColor = fromHexRGB(0x0078D7);
    HexColor cursorColor = fromHexRGB(0xFFFFFF);

    int padding = 6;
    std::size_t maxLength = 0;   // in characters, 0 = unlimited
    bool password = false;

    std::function<void(const std::string&)> onTextChanged;
    std::function<void(const std::string&)> onSubmit;
};

class TextInput : public TextLabel {
private:
    std::string placeholder_;
    HexColor placeholderColor_;

    HexColor focusedBgColor_;
    HexColor hoverBgColor_;
    HexColor borderColor_;
    HexColor focusedBorderColor_;
    HexColor cursorColor_;

    int padding_;
    std::size_t maxLength_;
    bool password_;

    bool focused_ = false;
    bool hovered_ = false;

    std::size_t cursorPosition_ = 0;   // byte index into text

    mutable int scrollX_ = 0;
    mutable Uint64 lastCursorBlink_ = 0;
    mutable bool cursorVisible_ = true;

    std::function<void(const std::string&)> onTextChanged_;
    std::function<void(const std::string&)> onSubmit_;

    // ---------- UTF-8 helpers ----------
    static std::size_t nextCharacter(const std::string& value, std::size_t position) {
        if (position >= value.size()) return value.size();
        ++position;
        while (position < value.size() &&
               (static_cast<unsigned char>(value[position]) & 0xC0) == 0x80) {
            ++position;
        }
        return position;
    }

    static std::size_t previousCharacter(const std::string& value, std::size_t position) {
        if (position == 0) return 0;
        --position;
        while (position > 0 &&
               (static_cast<unsigned char>(value[position]) & 0xC0) == 0x80) {
            --position;
        }
        return position;
    }

    static std::size_t countCharacters(const std::string& value) {
        std::size_t count = 0;
        for (unsigned char c : value) {
            if ((c & 0xC0) != 0x80) ++count;
        }
        return count;
    }

    // ---------- internals ----------
    void notifyChanged() {
        if (onTextChanged_) onTextChanged_(text);
    }

    void resetCursorBlink() {
        cursorVisible_ = true;
        lastCursorBlink_ = SDL_GetTicks();
    }

    // What actually gets drawn for a slice of the text (handles password mode)
    std::string displayString(const std::string& raw) const {
        if (!password_) return raw;
        return std::string(countCharacters(raw), '*');
    }

    int measure(const std::string& value) const {
        if (!font || value.empty()) return 0;
        int w = 0, h = 0;
        TTF_GetStringSize(font, value.c_str(), value.size(), &w, &h);
        return w;
    }

    void insertText(std::string input) {
        // strip control characters / newlines
        input.erase(
            std::remove_if(input.begin(), input.end(),
                [](unsigned char c) { return c < 0x20 || c == 0x7F; }),
            input.end()
        );
        if (input.empty()) return;

        if (maxLength_ > 0) {
            const std::size_t current = countCharacters(text);
            if (current >= maxLength_) return;

            const std::size_t allowed = maxLength_ - current;
            std::size_t bytePos = 0;
            std::size_t chars = 0;
            while (bytePos < input.size() && chars < allowed) {
                bytePos = nextCharacter(input, bytePos);
                ++chars;
            }
            input.resize(bytePos);
        }

        text.insert(cursorPosition_, input);
        cursorPosition_ += input.size();
        resetCursorBlink();
        notifyChanged();
    }

protected:
    HexColor getDrawBackgroundColor() const override {
        if (focused_) return focusedBgColor_;
        if (hovered_) return hoverBgColor_;
        return bgColor;
    }

public:
    explicit TextInput(const TextInputConfig& opts = {})
        : TextLabel(TextLabelConfig{
              .parent = opts.parent,
              .x = opts.x,
              .y = opts.y,
              .width = opts.width,
              .height = opts.height,
              .bgColor = opts.bgColor,
              .zIndex = opts.zIndex,
              .fontSize = opts.fontSize,
              .visible = opts.visible,
              .text = opts.text,
              .align = "left",
              .font = opts.font,
              .textcolor = opts.textcolor
          }),
          placeholder_(opts.placeholder),
          placeholderColor_(opts.placeholderColor),
          focusedBgColor_(opts.focusedBgColor),
          hoverBgColor_(opts.hoverBgColor),
          borderColor_(opts.borderColor),
          focusedBorderColor_(opts.focusedBorderColor),
          cursorColor_(opts.cursorColor),
          padding_(opts.padding),
          maxLength_(opts.maxLength),
          password_(opts.password),
          onTextChanged_(opts.onTextChanged),
          onSubmit_(opts.onSubmit) {
        cursorPosition_ = text.size();
        align = "left";
    }

    // ---------- setters ----------
    TextInput& setText(std::string value) {
        text = std::move(value);
        cursorPosition_ = text.size();
        scrollX_ = 0;
        resetCursorBlink();
        notifyChanged();
        return *this;
    }

    const std::string& getText() const { return text; }

    TextInput& setPlaceholder(std::string value) { placeholder_ = std::move(value); return *this; }
    TextInput& setPlaceholderColor(HexColor c) { placeholderColor_ = c; return *this; }
    TextInput& setFocusedBackgroundColor(HexColor c) { focusedBgColor_ = c; return *this; }
    TextInput& setHoverBackgroundColor(HexColor c) { hoverBgColor_ = c; return *this; }
    TextInput& setBorderColor(HexColor c) { borderColor_ = c; return *this; }
    TextInput& setFocusedBorderColor(HexColor c) { focusedBorderColor_ = c; return *this; }
    TextInput& setCursorColor(HexColor c) { cursorColor_ = c; return *this; }
    TextInput& setPadding(int value) { padding_ = std::max(0, value); return *this; }
    TextInput& setPassword(bool value) { password_ = value; return *this; }

    TextInput& setMaxLength(std::size_t value) {
        maxLength_ = value;
        return *this;
    }

    TextInput& setOnTextChanged(std::function<void(const std::string&)> cb) {
        onTextChanged_ = std::move(cb);
        return *this;
    }

    TextInput& setOnSubmit(std::function<void(const std::string&)> cb) {
        onSubmit_ = std::move(cb);
        return *this;
    }

    TextInput& setFocused(bool value) {
        if (focused_ == value) return *this;
        focused_ = value;
        resetCursorBlink();
        return *this;
    }

    TextInput& setHovered(bool value) {
        hovered_ = value;
        return *this;
    }

    bool isFocused() const { return focused_; }

    // ---------- chaining overrides ----------
    TextInput& setParent(Widget* v) { TextLabel::setParent(v); return *this; }
    TextInput& setX(Dim v) { TextLabel::setX(v); return *this; }
    TextInput& setY(Dim v) { TextLabel::setY(v); return *this; }
    TextInput& setWidth(Dim v) { TextLabel::setWidth(v); return *this; }
    TextInput& setHeight(Dim v) { TextLabel::setHeight(v); return *this; }
    TextInput& setPosition(Dim x_, Dim y_) { TextLabel::setPosition(x_, y_); return *this; }
    TextInput& setSize(Dim w, Dim h) { TextLabel::setSize(w, h); return *this; }
    TextInput& setBackgroundColor(HexColor c) { TextLabel::setBackgroundColor(c); return *this; }
    TextInput& setBackgroundColor(uint32_t rgb, Uint8 a = 255) { TextLabel::setBackgroundColor(rgb, a); return *this; }
    TextInput& setTextColor(HexColor c) { TextLabel::setTextColor(c); return *this; }
    TextInput& setTextColor(uint32_t rgb, Uint8 a = 255) { TextLabel::setTextColor(rgb, a); return *this; }
    TextInput& setFontSize(int v) { TextLabel::setFontSize(v); return *this; }
    TextInput& setFontFile(std::string p) { TextLabel::setFontFile(std::move(p)); return *this; }
    TextInput& setFont(TTF_Font* f) { TextLabel::setFont(f); return *this; }
    TextInput& setZIndex(int v) { TextLabel::setZIndex(v); return *this; }
    TextInput& setVisible(bool v) { TextLabel::setVisible(v); return *this; }
    TextInput& bringToFront() { TextLabel::bringToFront(); return *this; }
    TextInput& sendToBack() { TextLabel::sendToBack(); return *this; }

    // ---------- input ----------
    // Place the cursor at the character nearest to the clicked x position.
    void handleMouseDown(float mouseX) {
        if (!font) return;

        const auto real = get_real_size();
        const int local = static_cast<int>(mouseX) - real[0] - padding_ + scrollX_;

        std::size_t best = 0;
        int bestDistance = std::abs(local);   // distance to position 0

        std::size_t pos = 0;
        while (pos < text.size()) {
            pos = nextCharacter(text, pos);
            const int w = measure(displayString(text.substr(0, pos)));
            const int distance = std::abs(local - w);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = pos;
            }
        }

        cursorPosition_ = best;
        resetCursorBlink();
    }

    void handleEvent(const SDL_Event& event) {
        if (!focused_) return;

        if (event.type == SDL_EVENT_TEXT_INPUT) {
            insertText(event.text.text);
            return;
        }

        if (event.type != SDL_EVENT_KEY_DOWN) return;

        const bool ctrl = (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;

        if (ctrl && event.key.key == SDLK_V) {
            if (SDL_HasClipboardText()) {
                char* clip = SDL_GetClipboardText();
                if (clip) {
                    insertText(clip);
                    SDL_free(clip);
                }
            }
            return;
        }

        switch (event.key.key) {
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                if (!event.key.repeat && onSubmit_) onSubmit_(text);
                break;

            case SDLK_LEFT:
                cursorPosition_ = previousCharacter(text, cursorPosition_);
                resetCursorBlink();
                break;

            case SDLK_RIGHT:
                cursorPosition_ = nextCharacter(text, cursorPosition_);
                resetCursorBlink();
                break;

            case SDLK_HOME:
                cursorPosition_ = 0;
                resetCursorBlink();
                break;

            case SDLK_END:
                cursorPosition_ = text.size();
                resetCursorBlink();
                break;

            case SDLK_BACKSPACE:
                if (cursorPosition_ > 0) {
                    const std::size_t previous = previousCharacter(text, cursorPosition_);
                    text.erase(previous, cursorPosition_ - previous);
                    cursorPosition_ = previous;
                    resetCursorBlink();
                    notifyChanged();
                }
                break;

            case SDLK_DELETE:
                if (cursorPosition_ < text.size()) {
                    const std::size_t next = nextCharacter(text, cursorPosition_);
                    text.erase(cursorPosition_, next - cursorPosition_);
                    resetCursorBlink();
                    notifyChanged();
                }
                break;

            default:
                break;
        }
    }

    // ---------- drawing ----------
    void draw(SDL_Renderer* renderer) const override {
        if (!renderer || !visible) return;

        const auto real = get_real_size();
        const SDL_FRect box{
            static_cast<float>(real[0]), static_cast<float>(real[1]),
            static_cast<float>(real[2]), static_cast<float>(real[3])
        };

        // background
        const HexColor bg = getDrawBackgroundColor();
        SDL_SetRenderDrawColor(renderer, bg.r, bg.g, bg.b, bg.a);
        SDL_RenderFillRect(renderer, &box);

        if (font) {
            const int innerW = std::max(0, real[2] - padding_ * 2);
            const int lineH = TTF_GetFontHeight(font);

            const bool showPlaceholder =
                text.empty() && !focused_ && !placeholder_.empty();

            const std::string shown = showPlaceholder
                ? placeholder_
                : displayString(text);

            // horizontal scrolling: keep the cursor inside the visible area
            if (showPlaceholder) {
                scrollX_ = 0;
            } else {
                const int fullW = measure(shown);
                const int cursorPx =
                    measure(displayString(text.substr(0, cursorPosition_)));

                const int maxScroll = std::max(0, fullW - innerW + 1);
                scrollX_ = std::min(scrollX_, maxScroll);

                if (cursorPx - scrollX_ > innerW) scrollX_ = cursorPx - innerW;
                if (cursorPx - scrollX_ < 0) scrollX_ = cursorPx;
                scrollX_ = std::max(0, scrollX_);
            }

            const SDL_Rect clip{
                real[0] + padding_, real[1],
                innerW + 1, real[3]
            };
            SDL_SetRenderClipRect(renderer, &clip);

            // text
            if (!shown.empty()) {
                const HexColor tc = showPlaceholder ? placeholderColor_ : textcolor;
                const SDL_Color color{tc.r, tc.g, tc.b, tc.a};

                SDL_Surface* surface =
                    TTF_RenderText_Blended(font, shown.c_str(), shown.size(), color);

                if (surface) {
                    SDL_Texture* texture =
                        SDL_CreateTextureFromSurface(renderer, surface);

                    if (texture) {
                        const SDL_FRect dest{
                            static_cast<float>(real[0] + padding_ - scrollX_),
                            static_cast<float>(real[1]) +
                                (static_cast<float>(real[3]) - surface->h) / 2.0f,
                            static_cast<float>(surface->w),
                            static_cast<float>(surface->h)
                        };
                        SDL_RenderTexture(renderer, texture, nullptr, &dest);
                        SDL_DestroyTexture(texture);
                    }
                    SDL_DestroySurface(surface);
                }
            }

            // cursor
            if (focused_) {
                const Uint64 now = SDL_GetTicks();
                if (now - lastCursorBlink_ >= 500) {
                    cursorVisible_ = !cursorVisible_;
                    lastCursorBlink_ = now;
                }

                if (cursorVisible_) {
                    const int cursorPx =
                        measure(displayString(text.substr(0, cursorPosition_)));

                    const float cx =
                        static_cast<float>(real[0] + padding_ + cursorPx - scrollX_);
                    const float cy =
                        static_cast<float>(real[1] + (real[3] - lineH) / 2);

                    SDL_SetRenderDrawColor(renderer,
                        cursorColor_.r, cursorColor_.g, cursorColor_.b, cursorColor_.a);
                    SDL_RenderLine(renderer, cx, cy, cx, cy + static_cast<float>(lineH));
                }
            }

            SDL_SetRenderClipRect(renderer, nullptr);
        }

        // border
        const HexColor bc = focused_ ? focusedBorderColor_ : borderColor_;
        SDL_SetRenderDrawColor(renderer, bc.r, bc.g, bc.b, bc.a);
        SDL_RenderRect(renderer, &box);

        for (const Widget* child : sortedChildren()) {
            child->draw(renderer);
>>>>>>> 1c715b8b55c719fd16c13cbdb8a0c5489b18d601
        }
    }
};

struct RootConfig {
    std::string title = "My nyuGUI App";
    int width = 800;
    int height = 600;
    bool resizable = true;
    HexColor bgColor = fromHexRGB(0x000000);
};

class Root : public Widget {
private:
    bool initialized_ = false;
    bool ttfInitialized_ = false;
    TextInput* focusedInput_ = nullptr;
    TextInput* hoveredInput_ = nullptr;
    TextButton* hoveredButton_ = nullptr;
    TextButton* pressedButton_ = nullptr;

    TextInput* findInput(Widget* widget) const {
        while (widget) {
            if (auto* input = dynamic_cast<TextInput*>(widget)) {
                return input;
            }

            widget = widget->parent;
        }

        return nullptr;
    }

    TextButton* findButton(Widget* widget) const {
        while (widget) {
            if (auto* button = dynamic_cast<TextButton*>(widget)) {
                return button;
            }
            widget = widget->parent;
        }
        return nullptr;
    }

    void setFocus(TextInput* input) {
        if (focusedInput_ == input) return;

        if (focusedInput_) {
            focusedInput_->setFocused(false);
        }

        focusedInput_ = input;

        if (focusedInput_) {
            focusedInput_->setFocused(true);
            SDL_StartTextInput(window);
        } else {
            SDL_StopTextInput(window);
        }
    }

public:
    std::string title;
    int width = 800;
    int height = 600;
    bool resizable = true;

    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;

    explicit Root(const RootConfig& opts = {})
        : Widget(WidgetConfig{.bgColor = opts.bgColor}),
          title(opts.title),
          width(opts.width),
          height(opts.height),
          resizable(opts.resizable) {
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
            return;
        }

        if (!TTF_Init()) {
            std::cerr << "TTF_Init failed: " << SDL_GetError() << '\n';
        } else {
            ttfInitialized_ = true;
        }

        const SDL_WindowFlags flags =
            resizable ? SDL_WINDOW_RESIZABLE : 0;

        window = SDL_CreateWindow(title.c_str(), width, height, flags);

        if (!window) {
            std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
            if (ttfInitialized_) {
                TTF_Quit();
                ttfInitialized_ = false;
            }
            SDL_Quit();
            return;
        }

        renderer = SDL_CreateRenderer(window, nullptr);
        if (!renderer) {
            std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << '\n';
            SDL_DestroyWindow(window);
            window = nullptr;

            if (ttfInitialized_) {
                TTF_Quit();
                ttfInitialized_ = false;
            }
            SDL_Quit();
            return;
        }

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        initialized_ = true;
    }

    Root(const Root&) = delete;
    Root& operator=(const Root&) = delete;
    Root(Root&&) = delete;
    Root& operator=(Root&&) = delete;

    ~Root() override {
        focusedInput_ = nullptr;
        hoveredInput_ = nullptr;
        hoveredButton_ = nullptr;
        pressedButton_ = nullptr;

        if (renderer) {
            SDL_DestroyRenderer(renderer);
            renderer = nullptr;
        }

        if (window) {
            SDL_DestroyWindow(window);
            window = nullptr;
        }

        if (ttfInitialized_) {
            TTF_Quit();
            ttfInitialized_ = false;
        }

        if (initialized_) {
            SDL_Quit();
            initialized_ = false;
        }
    }

    std::array<int, 4> get_real_size() const override {
        int currentWidth = 0;
        int currentHeight = 0;

        if (window) {
            SDL_GetWindowSize(window, &currentWidth, &currentHeight);
        }

        return {0, 0, currentWidth, currentHeight};
    }

    Root& setTitle(std::string value) {
        title = std::move(value);
        if (window) {
            SDL_SetWindowTitle(window, title.c_str());
        }
        return *this;
    }

    Root& setSize(int newWidth, int newHeight) {
        if (newWidth <= 0 || newHeight <= 0) {
            std::cerr << "nyuGUI: window dimensions must be positive\n";
            return *this;
        }

        width = newWidth;
        height = newHeight;

        if (window) {
            SDL_SetWindowSize(window, width, height);
        }
        return *this;
    }

    Root& setResizable(bool enabled) {
        resizable = enabled;
        if (window) {
            SDL_SetWindowResizable(window, enabled);
        }
        return *this;
    }

    Root& setBackgroundColor(HexColor color) {
        Widget::setBackgroundColor(color);
        return *this;
    }

    Root& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        Widget::setBackgroundColor(rgb, alpha);
        return *this;
    }

    Root& setVisible(bool value) {
        Widget::setVisible(value);
        return *this;
    }

    void run() {
        if (!initialized_ || !window || !renderer) {
            std::cerr << "nyuGUI: cannot run because SDL initialization failed\n";
            return;
        }

        bool running = true;
        SDL_Event event{};

        while (running) {
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT) {
                    running = false;
                }

<<<<<<< HEAD
                if (focusedInput_ &&
                    (event.type == SDL_EVENT_TEXT_INPUT ||
                     event.type == SDL_EVENT_KEY_DOWN)) {
                    focusedInput_->handleEvent(event);
                }

                if (event.type == SDL_EVENT_MOUSE_MOTION) {
                    Widget* hit = hitTest(
                        static_cast<int>(event.motion.x),
                        static_cast<int>(event.motion.y)
                    );

                    TextButton* button = findButton(hit);
                    TextInput* input = findInput(hit);

                    if (hoveredInput_ != input) {
                        if (hoveredInput_) {
                            hoveredInput_->setHovered(false);
                        }

                        hoveredInput_ = input;

                        if (hoveredInput_) {
                            hoveredInput_->setHovered(true);
                        }
                    }

                    if (hoveredButton_ != button) {
                        if (hoveredButton_) {
                            hoveredButton_->setHovered(false);
                        }

                        hoveredButton_ = button;

                        if (hoveredButton_) {
                            hoveredButton_->setHovered(true);
                        }
                    }
                }

||||||| a6e95e8
=======
                // Forward typing and key events to the focused input
                if (focusedInput_ &&
                    (event.type == SDL_EVENT_TEXT_INPUT ||
                     event.type == SDL_EVENT_KEY_DOWN)) {
                    focusedInput_->handleEvent(event);
                }

                if (event.type == SDL_EVENT_MOUSE_MOTION) {
                    Widget* hit = hitTest(
                        static_cast<int>(event.motion.x),
                        static_cast<int>(event.motion.y)
                    );

                    TextButton* button = findButton(hit);
                    TextInput* input = findInput(hit);

                    if (hoveredInput_ != input) {
                        if (hoveredInput_) {
                            hoveredInput_->setHovered(false);
                        }

                        hoveredInput_ = input;

                        if (hoveredInput_) {
                            hoveredInput_->setHovered(true);
                        }
                    }

                    if (hoveredButton_ != button) {
                        if (hoveredButton_) {
                            hoveredButton_->setHovered(false);
                        }

                        hoveredButton_ = button;

                        if (hoveredButton_) {
                            hoveredButton_->setHovered(true);
                        }
                    }
                }

>>>>>>> 1c715b8b55c719fd16c13cbdb8a0c5489b18d601
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                    event.button.button == SDL_BUTTON_LEFT) {
                    Widget* hit = hitTest(
                        static_cast<int>(event.button.x),
                        static_cast<int>(event.button.y)
                    );

                    TextInput* clickedInput = findInput(hit);
                    setFocus(clickedInput);
                    if (clickedInput) {
                        clickedInput->handleMouseDown(event.button.x);
                    }

                    pressedButton_ = findButton(hit);

                    if (pressedButton_) {
                        pressedButton_->setPressed(true);
                        pressedButton_->bringToFront();
                    }
                }

                if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                    event.button.button == SDL_BUTTON_LEFT) {
                    Widget* hit = hitTest(
                        static_cast<int>(event.button.x),
                        static_cast<int>(event.button.y)
                    );

                    TextButton* releasedButton = findButton(hit);

                    if (pressedButton_) {
                        TextButton* originallyPressed = pressedButton_;
                        pressedButton_ = nullptr;
                        originallyPressed->setPressed(false);

                        if (originallyPressed == releasedButton) {
                            originallyPressed->click();
                        }
                    }
                }
            }

            SDL_SetRenderDrawColor(
                renderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a
            );
            SDL_RenderClear(renderer);

            draw(renderer);
            SDL_RenderPresent(renderer);
        }

        setFocus(nullptr);

        if (hoveredInput_) {
            hoveredInput_->setHovered(false);
            hoveredInput_ = nullptr;
        }

        if (hoveredButton_) {
            hoveredButton_->setHovered(false);
            hoveredButton_ = nullptr;
        }

        if (pressedButton_) {
            pressedButton_->setPressed(false);
            pressedButton_ = nullptr;
        }
    }
};
