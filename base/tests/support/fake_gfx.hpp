#pragma once

#include "core/host.hpp"

#include <map>
#include <string>
#include <vector>

/* Stand-in for the game's GFx API and its movies. */

namespace ol {

/* The parts of the game's holder -> movie -> definition and stage that the core reads. */
class FakeMovie {
  public:
    static constexpr char hudPath[] = "MovieView \"memory:$8041e300000,824569,0:str:00048\"";
    static constexpr char mapPath[] = "MovieView \"memory:$80616580000,314637,0:str:00049\"";

    /* Renders before the core uses a HUD movie, and enough of them to load its images as well. */
    static constexpr int32_t settleRenders = 60;
    static constexpr int32_t readyRenders = settleRenders + 5;

    FakeMovie(const char *path, uint32_t children);

    /* The core and the movies point into each other. */
    FakeMovie(const FakeMovie &) = delete;
    FakeMovie &operator=(const FakeMovie &) = delete;

    void render(int32_t times);

    /* The holder gets another movie, or none, as when a save is loaded. */
    void replaceWith(FakeMovie *next);

    /* Uses the same context as another movie. */
    void shareContextOf(const FakeMovie &other);

    [[nodiscard]] const void *context() const { return &context_; }

  private:
    alignas(8) uint8_t holder_[0x100] = {};
    alignas(8) uint8_t movie_[0x80] = {};
    alignas(8) uint8_t definition_[0x80] = {};
    alignas(8) uint8_t stage_[0x100] = {};
    alignas(8) uint8_t root_[0x100] = {};
    const void *rootSlot_ = nullptr;
    uint64_t context_ = 0;
};

/* An object in the movie. The movie's root has number 0. */
struct FakeObject {
    std::string name;
    std::string html; /* its htmlText */
    std::map<std::string, double> numbers;
    std::vector<uint64_t> children; /* from back to front */
    std::vector<std::string> drawn; /* on it, since it was cleared */
};

/* A round shape in one color. */
/* What becomes of one part of a color. */
struct FakeTint {
    double factor = 1.0;
    double offset = 0.0; /* 0 to 255 */

    [[nodiscard]] double white() const { return factor + black(); }
    [[nodiscard]] double black() const { return offset / 255.0; }
};

struct FakeRound {
    uint32_t color;
    double x;
    double width;
    double height;
};

struct FakeGfxState {
    std::map<uint64_t, FakeObject> objects;
    const void *lastContext = nullptr;
    int32_t builds = 0;
    bool isBroken = false; /* the movie cannot be used yet */
    int32_t draws = 0;
    int32_t calls = 0; /* of the engine, in the last render */
    int32_t loaders = 0;
    int32_t loads = 0;
    int32_t unloads = 0;
    int32_t loaderResizes = 0;
    int32_t unreleasedTexts = 0;
    int32_t movedValues = 0;       /* objects whose storage was reused while the engine still links to it */
    int32_t keptValues = 0;        /* objects that the core holds after the last render */
    double imageWidth = 64.0;      /* what every image reports; 0 while loading */
    double textWidth = 100.0;      /* and every text, unless letterWidth is set */
    double letterWidth = 0.0;      /* of one letter in every text */
    int32_t gradients = 0;         /* shapes filled with one by the last render */
    std::vector<uint32_t> fills;   /* the colors of the shapes in the last render */
    std::vector<FakeRound> rounds; /* also in the last render */
    bool hasButtonIcons = true;
    std::vector<int32_t> buttonIcons; /* each time one gets a picture */
    FakeTint tint[3] = {};            /* the last one that something got, for red, green and blue */
    std::string url;                  /* the last one requested */
    std::string text;                 /* all htmlText set by the last render */
};

extern FakeGfxState fakeGfx;

/* Puts an object of the game in another one, in front of what is there. Returns its number. */
uint64_t addFakeObject(uint64_t parent, const FakeObject &object);

/* Starts over and puts the fakes, with a picture for the header and footer, into a host. */
void installFakeGfx(Host &host);

/* Writes a pointer into a pretend object of the game. */
void putPointer(void *object, size_t place, const void *pointer);

} // namespace ol
