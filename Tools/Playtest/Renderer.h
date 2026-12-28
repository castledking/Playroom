#pragma once
#include "Frame.h"
#include <memory>

class Renderer {
  public:
    explicit Renderer(const play::Room& room);
    ~Renderer();
    static void verifyFonts();
    void draw(const play::Frame& frame, int width, int height);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
