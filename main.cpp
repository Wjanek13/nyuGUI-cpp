#include "nyuGUI.hpp"

int main() {
    Root app;

    app.setResizable(true);

    ImageLabel image;
    image.setSize(Dim{1.0f}, Dim{1.0f})
    .setImage("/home/jan/Dokumenty/cat.jpg")
    .setParent(&app)
    .setScaleMode(ScaleMode::Stretch);

    app.run();

    return 0;
}
