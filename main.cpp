#include "nyuGUI.hpp"

int main() {

    Root app;
    app.setResizable(true)
    .setTitle("nyuGUI test app")
    .setWidth(Dim{0.0f, 800})
    .setHeight(Dim{0.0f, 600});

    Widget widget;
    widget.setSize(Dim{0.1f, 0}, Dim{0.1f})
    .setPosition(Dim{0.5f, 0}, Dim{0.5f, 0})
    .setZIndex(1)
    .setBackgroundColor(fromHexRGB(0x0000FF))
    .setVisible(true)
    .setParent(&app);

    TextLabel title;
    title.setSize(Dim{0.5f, 0}, Dim{0.1f})
    .setPosition(Dim{0.25f, 0}, Dim{0.0f, 0})
    .setZIndex(1)
    .setText("Welcome to nyuGUI!")
    .setFontSize(35)
    .setFontFile("/usr/share/fonts/TTF/Iosevka-Thin.ttc")
    .setBackgroundColor(fromHexRGB(0x0000FF))
    .setVisible(true)
    .setParent(&app);

    TextButton button;
    button.setSize(Dim{0.5f, 0}, Dim{0.1f})
    .setPosition(Dim{0.45f, 0}, Dim{0.5f, 0})
    .setZIndex(2)
    .setText("Click Me!")
    .setFontSize(35)
    .setFontFile("/usr/share/fonts/TTF/Iosevka-Thin.ttc")
    .setBackgroundColor(fromHexRGB(0xFFFFFF))
    .setVisible(true)
    .setParent(&app);

    ImageLabel image;
    image.setSize(Dim{0.1f, 0}, Dim{0.1f})
    .setPosition(Dim{0.0f, 0}, Dim{0.0f, 0})
    .setZIndex(1)
    .setBackgroundColor(fromHexRGB(0x0000FF))
    .setVisible(true)
    .setParent(&app)
    .setImage("/home/jan/Dokumenty/cat.jpg")
    .setScaleMode(ScaleMode::Stretch); // Fit, Stretch or Crop

    app.run();
    return 0;
}
