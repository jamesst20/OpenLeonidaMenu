#include "core/api_pages.hpp"

#include "core/view.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/theme.hpp"

namespace ol {

namespace {

constexpr int32_t pathSize = ApiBox::Request::pathSize;

struct NamedButton {
    const char *name = nullptr;
    uint32_t button = 0;
    gfx::ButtonPicture picture = gfx::ButtonPicture::None;
};

constexpr NamedButton namedButtons[] = {
    {.name = "up", .button = buttons::padUp},
    {.name = "down", .button = buttons::padDown},
    {.name = "left", .button = buttons::padLeft, .picture = gfx::ButtonPicture::PadLeftRight},
    {.name = "right", .button = buttons::padRight, .picture = gfx::ButtonPicture::PadLeftRight},
    {.name = "cross", .button = buttons::cross, .picture = gfx::ButtonPicture::Cross},
    {.name = "circle", .button = buttons::circle, .picture = gfx::ButtonPicture::Circle},
    {.name = "square", .button = buttons::square, .picture = gfx::ButtonPicture::Square},
    {.name = "triangle", .button = buttons::triangle, .picture = gfx::ButtonPicture::Triangle},
    {.name = "l1", .button = buttons::l1},
    {.name = "r1", .button = buttons::r1},
    {.name = "l3", .button = buttons::l3, .picture = gfx::ButtonPicture::L3},
    {.name = "r3", .button = buttons::r3, .picture = gfx::ButtonPicture::R3},
};

/* The range of a number and the names of a choice. */
void writeLimits(JsonWriter &json, const Item &item) {
    if (item.kind() == ItemKind::Number) {
        const auto &[value, range, unit] = item.number();
        json.field("min", range->min);
        json.field("max", range->max);
        json.field("step", range->step);
        json.field("decimals", 0);
        json.field("unit", unit);
    } else if (item.kind() == ItemKind::Decimal) {
        const auto &[value, range, unit] = item.decimal();
        json.field("min", range->min, range->decimals);
        json.field("max", range->max, range->decimals);
        json.field("step", range->step, range->decimals);
        json.field("decimals", range->decimals);
        json.field("unit", unit);
    } else if (item.kind() == ItemKind::Choice) {
        json.list("names", [&] {
            const Names &names = item.choice().names;
            for (int32_t i = 0; names[i]; i++) {
                json.value(names[i]);
            }
        });
    }
}

void writeButtons(JsonWriter &json, const Navigation &navigation) {
    Hints hints;
    fillHints(hints, navigation);
    const auto actionOf = [&hints](gfx::ButtonPicture picture) -> const char * {
        for (int32_t i = 0; i < hints.count; i++) {
            if (picture != gfx::ButtonPicture::None && hints.list[i].picture == picture) {
                return hints.list[i].action;
            }
        }
        return nullptr;
    };
    json.list("buttons", [&] {
        for (const NamedButton &named : namedButtons) {
            if (!navigation.isOpen() || (navigation.usedButtons() & named.button) == 0) {
                continue;
            }
            json.object([&] {
                json.field("button", named.name);
                if (const char *action = actionOf(named.picture)) {
                    json.field("does", action);
                }
            });
        }
    });
}

bool isShown(const Navigation &navigation, const char *path) {
    char shown[pathSize];
    TextWriter out(shown);
    return navigation.isOpen() && writePathOf(out, navigation) && sameText(shown, path);
}

} // namespace

FoundPage openApiPage(const Navigation &navigation, const char *path) {
    if (isShown(navigation, path)) {
        return {.page = navigation.top().page, .isSteady = navigation.top().isSteady};
    }
    return openPage(path);
}

bool writePathOf(TextWriter &out, const Navigation &navigation) {
    const Navigation::Level &level = navigation.top();
    if (level.hasPath) {
        out.append(level.path.text);
    }
    return level.hasPath;
}

const char *kindOf(const Item &item) {
    switch (item.kind()) {
    case ItemKind::Section:
        return "section";
    case ItemKind::Note:
        return "note";
    case ItemKind::Action:
        return "action";
    case ItemKind::Toggle:
    case ItemKind::ToggleGroup:
        return "toggle";
    case ItemKind::Number:
    case ItemKind::Decimal:
        return "number";
    case ItemKind::Choice:
        return "choice";
    case ItemKind::Submenu:
        return item.confirmFunction() ? "action" : "page";
    case ItemKind::Info:
        return item.confirmFunction() ? "action" : "info";
    case ItemKind::Color:
        return "color";
    }
    return "info";
}

void writeValue(JsonWriter &json, const Item &item) {
    switch (item.kind()) {
    case ItemKind::Toggle:
    case ItemKind::ToggleGroup:
        json.field("value", item.switchState() == SwitchState::On);
        if (item.switchState() == SwitchState::Partial) {
            json.field("partial", true);
        }
        break;
    case ItemKind::Number:
        json.field("value", *item.number().value);
        break;
    case ItemKind::Decimal:
        json.field("value", *item.decimal().value, item.decimal().range->decimals);
        break;
    case ItemKind::Choice:
        json.field("value", *item.choice().index);
        break;
    case ItemKind::Color: {
        char text[8];
        TextWriter value(text);
        if (item.pickedColor() == noColor) {
            value.append("none");
        } else {
            value.append(HexColor{item.pickedColor()});
        }
        json.field("value", value.text());
        break;
    }
    case ItemKind::Submenu:
        if (!item.shownText()) {
            break;
        }
        [[fallthrough]];
    case ItemKind::Info: {
        char text[256];
        TextWriter value(text);
        writeItemValue(item, value);
        json.field("value", value.text());
        break;
    }
    default:
        break;
    }
}

void writeRow(JsonWriter &json, const Page &page, const Item &item, const char *id, const char *path) {
    json.field("id", id);
    json.field("kind", kindOf(item));
    json.field("label", item.label());
    if (item.explanation()) {
        json.field("about", item.explanation());
    }
    if (const Texture picture = page.picture ? page.picture(item) : Texture{}; picture.name != 0) {
        char name[24];
        TextWriter(name).append(Hex{picture.name}); /* as text, as it is too long for a number in most languages */
        json.field("picture", static_cast<const char *>(name));
    }
    if (item.isAvailable()) {
        if (const uint32_t color = item.currentColor(); color != noColor) {
            char text[8];
            TextWriter(text).append(HexColor{color});
            json.field("color", static_cast<const char *>(text));
        }
        writeValue(json, item);
        writeLimits(json, item);
    } else {
        json.field("available", false);
    }
    if (item.isDisabled()) {
        json.field("disabled", true);
    }
    if (item.isHidden()) {
        json.field("hidden", true);
    }
    if (item.hasDot()) {
        json.field("dot", true);
    }
    const bool hasValue = item.kind() == ItemKind::Number || item.kind() == ItemKind::Decimal ||
                          item.kind() == ItemKind::Choice || item.isSwitch();
    if (hasValue && item.confirmFunction()) {
        json.field("press", true);
    }
    if (item.kind() == ItemKind::Submenu && !item.confirmFunction() && path) {
        char below[pathSize];
        TextWriter out(below);
        out.append(path);
        if (*path != '\0') {
            out.append(pathDivider);
        }
        out.append(id);
        json.field("path", out.text());
        if (!hasSameRows(item.page())) {
            json.field("changes", true);
        }
    }
}

void writePage(JsonWriter &json, const Page &page, const char *path) {
    if (path) {
        json.field("path", path);
    } else {
        json.none("path");
    }
    json.field("title", page.title);
    if (!hasSameRows(page)) {
        json.field("changes", true);
    }
    RowIds ids;
    json.list("rows", [&] {
        for (const Item &item : page.items) {
            json.object([&] {
                if (item.isOnlyText()) {
                    json.field("kind", kindOf(item));
                    json.field("label", item.label());
                    return;
                }
                char id[rowIdCapacity];
                TextWriter out(id);
                ids.write(out, item);
                writeRow(json, page, item, id, path);
            });
        }
    });
}

void writeSelected(JsonWriter &json, const Navigation &navigation) {
    const Navigation::Level &level = navigation.top();
    const List<const Item> items = level.page->items;
    if (navigation.isOpen() && items.contains(level.cursor) && !items[level.cursor].isOnlyText()) {
        char id[rowIdCapacity];
        TextWriter out(id);
        writeRowId(out, *level.page, items[level.cursor]);
        json.field("selected", out.text());
    } else {
        json.none("selected");
    }
    writeButtons(json, navigation);
}

void writeMenu(JsonWriter &json, const Navigation &navigation) {
    const bool hasCategories = config.theme.style == static_cast<int32_t>(MenuStyle::Categories);
    json.field("inGame", isInPlay());
    json.field("open", navigation.isOpen());
    json.field("layout", hasCategories ? "categories" : "classic");
    writeSelected(json, navigation);
    if (!navigation.isOpen()) {
        return;
    }
    char path[pathSize];
    TextWriter out(path);
    const bool hasPath = writePathOf(out, navigation);
    writePage(json, *navigation.top().page, hasPath ? path : nullptr);
}

uint32_t buttonCalled(const char *name) {
    for (const NamedButton &named : namedButtons) {
        if (sameText(named.name, name)) {
            return named.button;
        }
    }
    return 0;
}

} // namespace ol
