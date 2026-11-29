#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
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

inline bool sameColor(const HexColor& a, const HexColor& b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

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

inline std::uint64_t& nyuGpuGeneration() {
    static std::uint64_t generation = 1;
    return generation;
}

inline void nyuDestroyTexture(SDL_Texture* texture, std::uint64_t generation) {
    if (texture && generation == nyuGpuGeneration()) {
        SDL_DestroyTexture(texture);
    }
}

class FontCache {
    struct Entry {
        TTF_Font* font = nullptr;
        int refs = 0;
    };

    static std::map<std::pair<std::string, int>, Entry>& entries() {
        static std::map<std::pair<std::string, int>, Entry> m;
        return m;
    }

public:
    static const std::string& defaultFontPath() {
        static const std::string path = "/usr/share/fonts/TTF/Hack-Regular.ttf";
        return path;
    }

    static TTF_Font* acquire(const std::string& path, int size) {
        auto key = std::make_pair(path, size);
        auto& m = entries();

        auto it = m.find(key);
        if (it != m.end()) {
            ++it->second.refs;
            return it->second.font;
        }

        TTF_Font* font = TTF_OpenFont(path.c_str(), static_cast<float>(size));
        if (!font) {
            return nullptr;
        }

        m[key] = Entry{font, 1};
        return font;
    }

    static void release(TTF_Font* font) {
        if (!font) return;

        auto& m = entries();
        for (auto it = m.begin(); it != m.end(); ++it) {
            if (it->second.font == font) {
                if (--it->second.refs <= 0) {
                    TTF_CloseFont(font);
                    m.erase(it);
                }
                return;
            }
        }
    }
    static void closeAll() {
        auto& m = entries();
        for (auto& [key, entry] : m) {
            if (entry.font) TTF_CloseFont(entry.font);
        }
        m.clear();
    }
};

struct ImageData {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
    bool owned = false;
    std::uint64_t generation = 0;

    ImageData() = default;
    ImageData(const ImageData&) = delete;
    ImageData& operator=(const ImageData&) = delete;

    ~ImageData() {
        if (owned) {
            nyuDestroyTexture(texture, generation);
        }
    }
};

class ImageCache {
    static std::map<std::string, std::weak_ptr<ImageData>>& entries() {
        static std::map<std::string, std::weak_ptr<ImageData>> m;
        return m;
    }

public:
    static int& maxDimension() {
        static int value = 2048;
        return value;
    }

    static std::shared_ptr<ImageData> get(SDL_Renderer* renderer, const std::string& path) {
        if (!renderer || path.empty()) return nullptr;

        auto& m = entries();

        auto it = m.find(path);
        if (it != m.end()) {
            if (auto existing = it->second.lock()) {
                if (existing->generation == nyuGpuGeneration()) {
                    return existing;
                }
            }
            m.erase(it);
        }

        SDL_Surface* surface = IMG_Load(path.c_str());
        if (!surface) {
            std::cerr << "nyuGUI: could not load image '" << path
                      << "': " << SDL_GetError() << '\n';
            return nullptr;
        }

        const int limit = maxDimension();
        if (limit > 0 && (surface->w > limit || surface->h > limit)) {
            const float scale =
                static_cast<float>(limit) /
                static_cast<float>(std::max(surface->w, surface->h));
            const int nw = std::max(1, static_cast<int>(surface->w * scale));
            const int nh = std::max(1, static_cast<int>(surface->h * scale));

            if (SDL_Surface* scaled =
                    SDL_ScaleSurface(surface, nw, nh, SDL_SCALEMODE_LINEAR)) {
                SDL_DestroySurface(surface);
                surface = scaled;
            }
        }

        SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
        if (!texture) {
            std::cerr << "nyuGUI: could not create image texture: "
                      << SDL_GetError() << '\n';
            SDL_DestroySurface(surface);
            return nullptr;
        }

        auto data = std::make_shared<ImageData>();
        data->texture = texture;
        data->width = surface->w;
        data->height = surface->h;
        data->owned = true;
        data->generation = nyuGpuGeneration();

        SDL_DestroySurface(surface);

        for (auto e = m.begin(); e != m.end();) {
            if (e->second.expired()) e = m.erase(e);
            else ++e;
        }

        m[path] = data;
        return data;
    }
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
    mutable std::vector<Widget*> children;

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

    const std::vector<Widget*>& orderedChildren() const {
        bool sorted = true;
        for (std::size_t i = 1; i < children.size(); ++i) {
            if (children[i - 1]->zIndex > children[i]->zIndex) {
                sorted = false;
                break;
            }
        }

        if (!sorted) {
            std::stable_sort(
                children.begin(),
                children.end(),
                [](const Widget* a, const Widget* b) {
                    return a->zIndex < b->zIndex;
                }
            );
        }
        return children;
    }

    std::vector<Widget*> sortedChildren() const {
        return orderedChildren();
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

        const auto& ordered = orderedChildren();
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

        for (const Widget* child : orderedChildren()) {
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
    mutable std::shared_ptr<ImageData> image_;
    mutable bool loadFailed_ = false;
    std::string imagePath_;

    void unloadTexture() {
        image_.reset();
        loadFailed_ = false;
    }

    bool loadTexture(SDL_Renderer* renderer) const {
        if (image_ && image_->generation == nyuGpuGeneration()) {
            return true;
        }
        image_.reset();

        if (loadFailed_ || imagePath_.empty() || !renderer) {
            return false;
        }

        image_ = ImageCache::get(renderer, imagePath_);
        if (!image_) {
            loadFailed_ = true;
            return false;
        }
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

    ~ImageLabel() override = default;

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

        auto data = std::make_shared<ImageData>();
        data->texture = texture;
        data->width = imageWidth;
        data->height = imageHeight;
        data->owned = false;
        data->generation = nyuGpuGeneration();
        image_ = std::move(data);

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
            image_->width > 0 && image_->height > 0) {

            const int imageWidth = image_->width;
            const int imageHeight = image_->height;

            SDL_FRect source{
                0.0f,
                0.0f,
                static_cast<float>(imageWidth),
                static_cast<float>(imageHeight)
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
                    source.x = (imageWidth - source.w) / 2.0f;
                } else {
                    source.h = source.w / targetAspect;
                    source.y = (imageHeight - source.h) / 2.0f;
                }
            }

            SDL_RenderTexture(renderer, image_->texture, &source, &target);
        }

        for (const Widget* child : orderedChildren()) {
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
    std::string fontPath_;
    bool externalFont_ = false;
    bool ownsFont_ = false;
    unsigned fontVersion_ = 0;

    mutable SDL_Texture* textTexture_ = nullptr;
    mutable std::uint64_t textTextureGeneration_ = 0;
    mutable std::string cachedText_;
    mutable HexColor cachedColor_{};
    mutable TTF_Font* cachedFont_ = nullptr;
    mutable unsigned cachedFontVersion_ = 0;
    mutable float cachedW_ = 0.0f;
    mutable float cachedH_ = 0.0f;

    void releaseFont() {
        if (ownsFont_ && font) {
            FontCache::release(font);
        }
        ownsFont_ = false;
    }

    bool reloadFont() {
        if (externalFont_ || fontSize <= 0) {
            return false;
        }

        const std::string& path =
            fontPath_.empty() ? FontCache::defaultFontPath() : fontPath_;

        TTF_Font* replacement = FontCache::acquire(path, fontSize);

        if (!replacement) {
            std::cerr << "nyuGUI: could not open font '" << path
                      << "': " << SDL_GetError() << '\n';
            return false;
        }

        releaseFont();
        font = replacement;
        ownsFont_ = true;
        ++fontVersion_;
        return true;
    }

protected:
    void releaseTextTexture() const {
        nyuDestroyTexture(textTexture_, textTextureGeneration_);
        textTexture_ = nullptr;
        cachedText_.clear();
        cachedText_.shrink_to_fit();
    }

    SDL_Texture* getTextTexture(SDL_Renderer* renderer,
                                const std::string& value,
                                HexColor color,
                                float& outW,
                                float& outH) const {
        if (!font || value.empty() || !renderer) {
            releaseTextTexture();
            return nullptr;
        }

        const bool valid =
            textTexture_ &&
            textTextureGeneration_ == nyuGpuGeneration() &&
            cachedFont_ == font &&
            cachedFontVersion_ == fontVersion_ &&
            sameColor(cachedColor_, color) &&
            cachedText_ == value;

        if (valid) {
            outW = cachedW_;
            outH = cachedH_;
            return textTexture_;
        }

        releaseTextTexture();

        const SDL_Color sdlColor{color.r, color.g, color.b, color.a};
        SDL_Surface* surface =
            TTF_RenderText_Blended(font, value.c_str(), value.size(), sdlColor);

        if (!surface) {
            return nullptr;
        }

        textTexture_ = SDL_CreateTextureFromSurface(renderer, surface);
        cachedW_ = static_cast<float>(surface->w);
        cachedH_ = static_cast<float>(surface->h);
        SDL_DestroySurface(surface);

        if (!textTexture_) {
            return nullptr;
        }

        textTextureGeneration_ = nyuGpuGeneration();
        cachedText_ = value;
        cachedColor_ = color;
        cachedFont_ = font;
        cachedFontVersion_ = fontVersion_;

        outW = cachedW_;
        outH = cachedH_;
        return textTexture_;
    }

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
            externalFont_ = true;
            ownsFont_ = false;
            ++fontVersion_;
        } else {
            reloadFont();
        }

        if (align != "left" && align != "center" && align != "right") {
            align = "center";
        }
    }

    ~TextLabel() override {
        releaseTextTexture();
        releaseFont();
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

        if (externalFont_) {
            std::cerr << "nyuGUI: setFontSize cannot resize an externally "
                         "provided TTF_Font; use setFontFile instead\n";
            return *this;
        }

        const int oldSize = fontSize;
        fontSize = value;
        if (!reloadFont()) {
            fontSize = oldSize;
        }
        return *this;
    }

    TextLabel& setFontFile(std::string path) {
        if (path.empty()) {
            std::cerr << "nyuGUI: font path cannot be empty\n";
            return *this;
        }

        const std::string oldPath = fontPath_;
        const bool oldExternal = externalFont_;

        fontPath_ = std::move(path);
        externalFont_ = false;

        if (!reloadFont()) {
            fontPath_ = oldPath;
            externalFont_ = oldExternal;
        }
        return *this;
    }

    TextLabel& setFont(TTF_Font* value) {
        releaseFont();

        font = value;
        ownsFont_ = false;
        externalFont_ = true;
        fontPath_.clear();
        ++fontVersion_;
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

        float textW = 0.0f;
        float textH = 0.0f;
        SDL_Texture* texture =
            getTextTexture(renderer, drawText, drawTextColor, textW, textH);

        if (texture) {
            float textX = xPos;
            if (align == "center") {
                textX = xPos + (w - textW) / 2.0f;
            } else if (align == "right") {
                textX = xPos + w - textW;
            }

            const float textY = yPos + (h - textH) / 2.0f;
            const SDL_FRect destination{textX, textY, textW, textH};

            SDL_RenderTexture(renderer, texture, nullptr, &destination);
        }

        for (const Widget* child : orderedChildren()) {
            child->draw(renderer);
        }
    }
};

class TextButton : public TextLabel {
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
    TextButton() {
        TextLabel::setBackgroundColor(normalColor_);
    }

    TextButton& setOnClick(std::function<void()> callback) {
        onClick_ = std::move(callback);
        return *this;
    }

    void click() {
        if (onClick_) {
            onClick_();
        }
    }

    TextButton& setBackgroundColor(HexColor color) {
        normalColor_ = color;
        TextLabel::setBackgroundColor(color);
        return *this;
    }

    TextButton& setBackgroundColor(uint32_t rgb, Uint8 alpha = 255) {
        return setBackgroundColor(fromHexRGB(rgb, alpha));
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

    static std::size_t countCharacters(const std::string& value, std::size_t byteLimit) {
        std::size_t count = 0;
        const std::size_t end = std::min(byteLimit, value.size());
        for (std::size_t i = 0; i < end; ++i) {
            if ((static_cast<unsigned char>(value[i]) & 0xC0) != 0x80) ++count;
        }
        return count;
    }

    static std::size_t countCharacters(const std::string& value) {
        return countCharacters(value, value.size());
    }

    void notifyChanged() {
        if (onTextChanged_) onTextChanged_(text);
    }

    void resetCursorBlink() {
        cursorVisible_ = true;
        lastCursorBlink_ = SDL_GetTicks();
    }

    int measureBytes(const char* data, std::size_t length) const {
        if (!font || !data || length == 0) return 0;
        int w = 0, h = 0;
        TTF_GetStringSize(font, data, length, &w, &h);
        return w;
    }

    int prefixWidth(std::size_t bytePos) const {
        bytePos = std::min(bytePos, text.size());

        if (!password_) {
            return measureBytes(text.c_str(), bytePos);
        }

        const std::string masked(countCharacters(text, bytePos), '*');
        return measureBytes(masked.c_str(), masked.size());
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
            const int w = prefixWidth(pos);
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

            std::string masked;
            const std::string* shown = &text;
            if (showPlaceholder) {
                shown = &placeholder_;
            } else if (password_) {
                masked.assign(countCharacters(text), '*');
                shown = &masked;
            }

            int cursorPx = 0;

            if (showPlaceholder) {
                scrollX_ = 0;
            } else {
                const int fullW = measureBytes(shown->c_str(), shown->size());
                cursorPx = prefixWidth(cursorPosition_);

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

            float texW = 0.0f;
            float texH = 0.0f;
            const HexColor tc = showPlaceholder ? placeholderColor_ : textcolor;
            SDL_Texture* texture = getTextTexture(renderer, *shown, tc, texW, texH);

            if (texture) {
                const SDL_FRect dest{
                    static_cast<float>(real[0] + padding_ - scrollX_),
                    static_cast<float>(real[1]) +
                        (static_cast<float>(real[3]) - texH) / 2.0f,
                    texW,
                    texH
                };
                SDL_RenderTexture(renderer, texture, nullptr, &dest);
            }

            if (focused_) {
                const Uint64 now = SDL_GetTicks();
                if (now - lastCursorBlink_ >= 500) {
                    cursorVisible_ = !cursorVisible_;
                    lastCursorBlink_ = now;
                }

                if (cursorVisible_) {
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

        for (const Widget* child : orderedChildren()) {
            child->draw(renderer);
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
    bool vsyncEnabled_ = false;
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
        vsyncEnabled_ = SDL_SetRenderVSync(renderer, 1);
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
            ++nyuGpuGeneration();
            SDL_DestroyRenderer(renderer);
            renderer = nullptr;
        }

        if (window) {
            SDL_DestroyWindow(window);
            window = nullptr;
        }

        if (ttfInitialized_) {
            FontCache::closeAll();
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

            if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
                SDL_Delay(50);
                continue;
            }

            SDL_SetRenderDrawColor(
                renderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a
            );
            SDL_RenderClear(renderer);

            draw(renderer);
            SDL_RenderPresent(renderer);

            if (!vsyncEnabled_) {
                SDL_Delay(8);
            }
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
