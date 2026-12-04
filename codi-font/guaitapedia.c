#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <input/input.h>
#include <storage/storage.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "latin_glyphs.h"

#define BOOK "/ext/apps_data/guaitapedia/"
#define PAGE_LINES 4
#define LINE_BYTES 49
#define SEARCH_MAX 22

typedef enum {Home, Search, Results, Categories, Topics, Reader, Missing} Screen;
#define CATEGORY_RECORD_SIZE 72
#define CATEGORY_HISTORY 12
#define SUBCATEGORY_FLAG UINT32_C(0x80000000)

typedef struct {
    uint32_t first;
    uint32_t count;
    char name[64];
} Category;

typedef struct {
    uint32_t category;
    uint32_t member;
} CategoryPosition;

typedef struct {
    char title[256];
    uint8_t file;
    uint8_t flags;
    uint32_t offset;
} Item;

typedef struct {
    FuriMutex* lock;
    FuriMessageQueue* keys;
    Storage* storage;
    File* index;
    File* pointers;
    File* article;
    File* category_index;
    File* category_members;
    Screen screen;
    Screen return_to;
    unsigned home;
    bool search_categories;
    uint32_t category_match;
    uint32_t category;
    uint32_t category_count;
    Category category_info;
    uint32_t member;
    uint32_t member_id;
    bool member_ok;
    uint8_t depth;
    CategoryPosition history[CATEGORY_HISTORY];
    char suggestion[256];
    bool running;
    char query[SEARCH_MAX + 1];
    size_t length;
    size_t letter;
    uint32_t count;
    uint32_t result;
    uint32_t start;
    uint32_t end;
    uint32_t page;
    uint32_t next;
    char title[256];
    char lines[PAGE_LINES][LINE_BYTES];
} App;

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 '-.";

static uint32_t get32(const uint8_t* bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

static bool read_at(File* file, uint32_t offset, void* dest, size_t size) {
    return storage_file_seek(file, offset, true) && storage_file_read(file, dest, size) == size;
}

static bool item_at(App* app, uint32_t n, Item* item) {
    uint8_t offset[4];
    uint8_t size;
    uint8_t tail[6];
    if(n >= app->count || !read_at(app->pointers, n * 4, offset, sizeof(offset))) return false;
    if(!read_at(app->index, get32(offset), &size, 1)) return false;
    if(storage_file_read(app->index, item->title, size) != size ||
       storage_file_read(app->index, tail, sizeof(tail)) != sizeof(tail)) return false;
    item->title[size] = '\0';
    item->flags = tail[0];
    item->file = tail[1];
    item->offset = get32(tail + 2);
    return true;
}

static uint32_t lower_bound(App* app, const char* key) {
    uint32_t low = 0;
    uint32_t high = app->count;
    Item item;
    while(low < high) {
        uint32_t middle = low + (high - low) / 2;
        if(!item_at(app, middle, &item)) return app->count;
        if(strcasecmp(item.title, key) < 0) low = middle + 1;
        else high = middle;
    }
    return low;
}

static bool category_at(App* app, uint32_t index, Category* cat);

static void category_key(const char* name, char key[64]) {
    const unsigned char* text = (const unsigned char*)name;
    unsigned n = 0;
    while(*text && n < 63) {
        unsigned c = *text++;
        if((c == 0xc2 || c == 0xc3) && (*text & 0xc0) == 0x80)
            c = ((c & 31) << 6) | (*text++ & 63);
        if(c >= 192) {
            static const char fold[] =
                "aaaaaa?ceeeeiiii?nooooo?ouuuuy??aaaaaa?ceeeeiiii?nooooo?ouuuuy?y";
            c = fold[c - 192];
        }
        if(c >= 128) c = '?';
        if(c >= 'A' && c <= 'Z') c += 'a' - 'A';
        key[n++] = c;
    }
    key[n] = 0;
}

static void suggest_category(App* app) {
    uint32_t low = 0, high = app->category_count;
    Category cat;
    char key[64];
    while(low < high) {
        uint32_t middle = low + (high - low) / 2;
        if(!category_at(app, middle, &cat)) return;
        category_key(cat.name, key);
        if(strcasecmp(key, app->query) < 0) low = middle + 1;
        else high = middle;
    }
    app->category_match = low;
    if(app->length && category_at(app, low, &cat)) {
        category_key(cat.name, key);
        if(!strncasecmp(key, app->query, app->length)) strcpy(app->suggestion, cat.name);
    }
}

static void suggest(App* app) {
    Item item;
    app->suggestion[0] = 0;
    if(app->search_categories) {
        suggest_category(app);
        return;
    }
    app->result = lower_bound(app, app->query);
    if(app->length && item_at(app, app->result, &item) &&
       !strncasecmp(item.title, app->query, app->length))
        strcpy(app->suggestion, item.title);
}

static void load_page(App* app, uint32_t offset) {
    app->page = offset;
    memset(app->lines, 0, sizeof(app->lines));
    if(offset >= app->end || !storage_file_seek(app->article, offset, true)) {
        app->next = app->end;
        return;
    }
    uint8_t buffer[PAGE_LINES * LINE_BYTES];
    size_t remaining = app->end - offset;
    size_t n = storage_file_read(app->article, buffer, remaining < sizeof(buffer) ? remaining : sizeof(buffer));
    size_t position = 0;
    for(size_t row = 0; row < PAGE_LINES && position < n; ++row) {
        size_t first = position;
        while(position < n && buffer[position] != '\n') ++position;
        size_t length = position - first;
        if(length >= LINE_BYTES) length = LINE_BYTES - 1;
        memcpy(app->lines[row], buffer + first, length);
        if(position < n) ++position;
    }
    app->next = offset + position;
}

static void previous_page(App* app) {
    uint32_t offset = app->page;
    if(offset <= app->start) return;
    uint8_t buffer[PAGE_LINES * LINE_BYTES + 1];
    uint32_t count = offset - app->start;
    if(count > sizeof(buffer)) count = sizeof(buffer);
    uint32_t first = offset - count;
    if(!read_at(app->article, first, buffer, count)) return;
    unsigned boundaries = 0;
    for(uint32_t n = count; n > 0; --n) {
        if(buffer[n - 1] == '\n' && ++boundaries == PAGE_LINES + 1) {
            load_page(app, first + n);
            return;
        }
    }
    load_page(app, app->start);
}

static bool open_article(App* app) {
    Item item;
    char path[80];
    uint8_t header[5];
    if(!item_at(app, app->result, &item)) return false;
    snprintf(path, sizeof(path), BOOK "T%03u.dat", (unsigned)item.file);
    if(storage_file_is_open(app->article)) storage_file_close(app->article);
    if(!storage_file_open(app->article, path, FSAM_READ, FSOM_OPEN_EXISTING)) return false;
    if(!read_at(app->article, item.offset, header, sizeof(header))) return false;
    const uint32_t data = item.offset + sizeof(header) + header[4];
    const uint32_t body = get32(header);
    if(data > storage_file_size(app->article) || body > storage_file_size(app->article) - data)
        return false;
    if(storage_file_read(app->article, app->title, header[4]) != header[4]) return false;
    app->title[header[4]] = '\0';
    app->start = data;
    app->end = data + body;
    load_page(app, data);
    return true;
}

static void draw_latin(Canvas* canvas, int x, int baseline, const char* text) {
    const uint8_t* bytes = (const uint8_t*)text;
    while(*bytes && x < 128) {
        uint16_t glyph = *bytes++;
        if((glyph == 0xc2 || glyph == 0xc3) && (*bytes & 0xc0) == 0x80)
            glyph = ((glyph & 0x1f) << 6) | (*bytes++ & 0x3f);
        else if(glyph >= 128)
            glyph = '?';
        if(glyph < 32) glyph = ' ';
        if(x + 6 > 128) break;
        canvas_draw_xbm(canvas, x, baseline - 7, 6, 10, latin_glyphs[glyph - 32]);
        x += 6;
    }
}

// A full row holds 21 glyphs at six pixels per glyph. Keep Latin-1
// UTF-8 pairs together, prefer a word boundary and elide only the final row.
static const char* text_end(const char* text, unsigned limit, const char** space) {
    const char* cursor = text;
    if(space) *space = NULL;
    for(unsigned n = 0; *cursor && n < limit; ++n) {
        if(space && *cursor == ' ' && cursor > text) *space = cursor;
        const unsigned char first = (unsigned char)*cursor++;
        if((first == 0xc2 || first == 0xc3) && ((unsigned char)*cursor & 0xc0) == 0x80)
            ++cursor;
    }
    return cursor;
}

static void draw_title_two_lines(Canvas* canvas, int baseline, const char* title) {
    const char* space;
    const char* end = text_end(title, 21, &space);
    if(!*end) {
        draw_latin(canvas, 0, baseline, title);
        return;
    }
    if(space && *end != ' ') end = space;
    char line[43];
    size_t count = end - title;
    memcpy(line, title, count);
    line[count] = 0;
    draw_latin(canvas, 0, baseline, line);

    while(*end == ' ') ++end;
    const char* tail = text_end(end, 21, NULL);
    if(!*tail) {
        draw_latin(canvas, 0, baseline + 10, end);
        return;
    }
    count = text_end(end, 18, NULL) - end;
    memcpy(line, end, count);
    memcpy(line + count, "...", 4);
    draw_latin(canvas, 0, baseline + 10, line);
}

static void draw(Canvas* canvas, void* context) {
    App* app = context;
    furi_mutex_acquire(app->lock, FuriWaitForever);
    canvas_clear(canvas);
    canvas_set_font(canvas, FontSecondary);
    if(app->screen == Reader) {
        draw_latin(canvas, 0, 9, app->title);
        canvas_draw_line(canvas, 0, 11, 127, 11);
        for(int i = 0; i < PAGE_LINES; ++i) draw_latin(canvas, 0, 21 + i * 10, app->lines[i]);
        draw_latin(canvas, 0, 63, app->next < app->end ? "Amunt / Avall" : "Fi de l'article");
    } else {
        draw_latin(canvas, 0, 10, "GuaitaPedia en català");
        if(app->screen == Missing) {
            draw_latin(canvas, 0, 29, "Falta la base a la SD");
            draw_latin(canvas, 0, 44, "Ves a la guia de la SD");
        } else if(app->screen == Home) {
            const char* options[] = {"Cerca", "Article a l'atzar", "Categories", "Cerca categories"};
            for(unsigned i = 0; i < COUNT_OF(options); ++i) {
                if(i == app->home) draw_latin(canvas, 0, 23 + i * 12, ">");
                draw_latin(canvas, 10, 23 + i * 12, options[i]);
            }
        } else if(app->screen == Search) {
            if(app->search_categories) {
                canvas_clear(canvas);
                draw_latin(canvas, 0, 10, "Cerca categories");
            }
            char picked[24];
            snprintf(picked, sizeof(picked), "< %c >", alphabet[app->letter]);
            draw_latin(canvas, 0, 22, app->query);
            draw_latin(canvas, 0, 34, picked);
            if(app->search_categories && app->suggestion[0]) {
                draw_title_two_lines(canvas, 45, app->suggestion);
            } else {
                if(app->suggestion[0]) draw_latin(canvas, 0, 47, app->suggestion);
                draw_latin(canvas, 0, 62, app->suggestion[0] ? "Amunt obre / Avall" : "OK afegeix / Avall");
            }
        } else if(app->screen == Categories) {
            if(app->category_count) {
                char position[22];
                snprintf(position, sizeof(position), "%lu / %lu",
                         (unsigned long)(app->category + 1), (unsigned long)app->category_count);
                draw_title_two_lines(canvas, 25, app->category_info.name);
                draw_latin(canvas, 0, 49, position);
                draw_latin(canvas, 0, 62, "Fletxes mou / OK obre");
            } else {
                draw_latin(canvas, 0, 27, "Falta l'índex");
                draw_latin(canvas, 0, 42, "de categories a SD");
            }
        } else if(app->screen == Topics) {
            draw_title_two_lines(canvas, 21, app->category_info.name);
            if(app->member_ok) {
                draw_latin(canvas, 0, 41, app->member_id & SUBCATEGORY_FLAG ? "Subcategoria" : "Article");
            }
            draw_title_two_lines(canvas, 51, app->title);
        } else {
            draw_latin(canvas, 0, 25, app->title);
            draw_latin(canvas, 0, 52, "OK obre / Amunt-Avall");
            draw_latin(canvas, 0, 63, "Enrere cerca");
        }
    }
    furi_mutex_release(app->lock);
}

static void on_input(InputEvent* event, void* context) {
    App* app = context;
    if(event->type == InputTypeShort || event->type == InputTypeRepeat)
        furi_message_queue_put(app->keys, &event->key, 0);
}

static void show_result(App* app) {
    Item item;
    if(item_at(app, app->result, &item) &&
       (!app->length || strncasecmp(item.title, app->query, app->length) == 0)) {
        strcpy(app->title, item.title);
    } else {
        strcpy(app->title, "Cap resultat");
    }
}

static void read_selected(App* app, Screen back) {
    if(open_article(app)) {
        app->return_to = back;
        app->screen = Reader;
    }
}

static void random_article(App* app) {
    Item item;
    for(unsigned attempt = 0; attempt < 32; ++attempt) {
        app->result = furi_hal_random_get() % app->count;
        if(item_at(app, app->result, &item) && !(item.flags & 20)) {
            read_selected(app, Home);
            return;
        }
    }
}

static bool category_at(App* app, uint32_t index, Category* cat) {
    uint8_t raw[CATEGORY_RECORD_SIZE];
    if(index >= app->category_count ||
       !read_at(app->category_index, index * CATEGORY_RECORD_SIZE, raw, sizeof(raw))) return false;
    cat->first = get32(raw);
    cat->count = get32(raw + 4);
    memcpy(cat->name, raw + 8, sizeof(cat->name));
    cat->name[sizeof(cat->name) - 1] = 0;
    return true;
}

static void select_category(App* app, uint32_t index) {
    if(category_at(app, index, &app->category_info)) app->category = index;
}

static void select_member(App* app, uint32_t n) {
    uint8_t raw[4];
    app->member = n;
    app->member_ok = false;
    strcpy(app->title, "Sense articles");
    if(n >= app->category_info.count ||
       !read_at(app->category_members, (app->category_info.first + n) * 4, raw, sizeof(raw))) return;
    app->member_id = get32(raw);
    if(app->member_id & SUBCATEGORY_FLAG) {
        Category cat;
        if(!category_at(app, app->member_id & ~SUBCATEGORY_FLAG, &cat)) return;
        strcpy(app->title, cat.name);
    } else {
        Item item;
        if(!item_at(app, app->member_id, &item)) return;
        strcpy(app->title, item.title);
    }
    app->member_ok = true;
}

static uint32_t move_entry(uint32_t n, uint32_t count, InputKey key) {
    if(!count) return 0;
    if(key == InputKeyUp) return n ? n - 1 : count - 1;
    if(key == InputKeyDown) return (n + 1) % count;
    uint32_t step = count > 128 ? 128 : 10;
    if(key == InputKeyLeft) return n > step ? n - step : 0;
    return n + step < count ? n + step : count - 1;
}

static void handle_key(App* app, InputKey key) {
    if(app->screen == Missing) {
        if(key == InputKeyBack) app->running = false;
    } else if(app->screen == Home) {
        if(key == InputKeyBack) app->running = false;
        else if(key == InputKeyUp) app->home = (app->home + 3) % 4;
        else if(key == InputKeyDown) app->home = (app->home + 1) % 4;
        else if(key == InputKeyOk) {
            if(app->home == 0 || (app->home == 3 && app->category_count)) {
                if(app->search_categories != (app->home == 3)) {
                    app->query[0] = 0;
                    app->length = 0;
                    app->letter = 0;
                }
                app->search_categories = app->home == 3;
                suggest(app);
                app->screen = Search;
            } else if(app->home == 1) random_article(app);
            else {
                app->depth = 0;
                select_category(app, app->category);
                app->screen = Categories;
            }
        }
    } else if(app->screen == Search) {
        if(key == InputKeyBack) {
            if(app->length) {
                app->query[--app->length] = 0;
                suggest(app);
            } else app->screen = Home;
        } else if(key == InputKeyLeft) {
            app->letter = (app->letter + sizeof(alphabet) - 2) % (sizeof(alphabet) - 1);
        } else if(key == InputKeyRight) {
            app->letter = (app->letter + 1) % (sizeof(alphabet) - 1);
        } else if(key == InputKeyOk && app->length < SEARCH_MAX) {
            app->query[app->length++] = alphabet[app->letter];
            app->query[app->length] = 0;
            suggest(app);
        } else if(key == InputKeyUp && app->suggestion[0]) {
            if(app->search_categories) {
                app->depth = 0;
                select_category(app, app->category_match);
                select_member(app, 0);
                app->screen = Topics;
            } else read_selected(app, Search);
        } else if(key == InputKeyDown) {
            if(app->search_categories) {
                if(app->category_match < app->category_count)
                    select_category(app, app->category_match);
                app->depth = 0;
                app->screen = Categories;
            } else {
                show_result(app);
                app->screen = Results;
            }
        }
    } else if(app->screen == Results) {
        if(key == InputKeyBack) {
            suggest(app);
            app->screen = Search;
        } else if(key == InputKeyOk && strcmp(app->title, "Cap resultat")) read_selected(app, Results);
        else if(key == InputKeyUp || key == InputKeyDown) {
            uint32_t next = key == InputKeyUp ? app->result - 1 : app->result + 1;
            Item item;
            if(item_at(app, next, &item) &&
               (!app->length || strncasecmp(item.title, app->query, app->length) == 0)) {
                app->result = next;
                show_result(app);
            }
        }
    } else if(app->screen == Categories) {
        if(key == InputKeyBack) app->screen = Home;
        else if(app->category_count) {
            if(key == InputKeyOk) {
                select_member(app, 0);
                app->screen = Topics;
            } else select_category(app, move_entry(app->category, app->category_count, key));
        }
    } else if(app->screen == Topics) {
        if(key == InputKeyBack) {
            if(app->depth) {
                CategoryPosition previous = app->history[--app->depth];
                select_category(app, previous.category);
                select_member(app, previous.member);
            } else app->screen = Categories;
        } else if(key == InputKeyOk) {
            if(app->member_ok && (app->member_id & SUBCATEGORY_FLAG)) {
                if(app->depth < CATEGORY_HISTORY) {
                    app->history[app->depth++] = (CategoryPosition){app->category, app->member};
                    select_category(app, app->member_id & ~SUBCATEGORY_FLAG);
                    select_member(app, 0);
                }
            } else if(app->member_ok) {
                app->result = app->member_id;
                read_selected(app, Topics);
            }
        } else select_member(app, move_entry(app->member, app->category_info.count, key));
    } else {
        if(key == InputKeyBack) {
            app->screen = app->return_to;
            if(app->screen == Results || app->screen == Topics) {
                Item item;
                if(item_at(app, app->result, &item)) strcpy(app->title, item.title);
            }
        } else if(key == InputKeyDown && app->next < app->end) load_page(app, app->next);
        else if(key == InputKeyUp) previous_page(app);
    }
}

int32_t guaitapedia_app(void* context) {
    UNUSED(context);
    App* app = calloc(1, sizeof(App));
    app->lock = furi_mutex_alloc(FuriMutexTypeNormal);
    app->keys = furi_message_queue_alloc(8, sizeof(InputKey));
    app->storage = furi_record_open(RECORD_STORAGE);
    app->index = storage_file_alloc(app->storage);
    app->pointers = storage_file_alloc(app->storage);
    app->article = storage_file_alloc(app->storage);
    app->category_index = storage_file_alloc(app->storage);
    app->category_members = storage_file_alloc(app->storage);
    if(storage_file_open(app->category_index, BOOK "cats.idx", FSAM_READ, FSOM_OPEN_EXISTING) &&
       storage_file_open(app->category_members, BOOK "cats.dat", FSAM_READ, FSOM_OPEN_EXISTING)) {
        uint64_t size = storage_file_size(app->category_index);
        if(size % CATEGORY_RECORD_SIZE == 0 && size <= UINT32_MAX)
            app->category_count = size / CATEGORY_RECORD_SIZE;
    }
    app->running = true;
    if(storage_file_open(app->index, BOOK "wiki.idx", FSAM_READ, FSOM_OPEN_EXISTING) &&
       storage_file_open(app->pointers, BOOK "wiki.ptr", FSAM_READ, FSOM_OPEN_EXISTING))
        app->count = storage_file_size(app->pointers) / 4;
    app->screen = app->count ? Home : Missing;

    Gui* gui = furi_record_open(RECORD_GUI);
    ViewPort* viewport = view_port_alloc();
    view_port_draw_callback_set(viewport, draw, app);
    view_port_input_callback_set(viewport, on_input, app);
    gui_add_view_port(gui, viewport, GuiLayerFullscreen);
    while(app->running) {
        InputKey key;
        if(furi_message_queue_get(app->keys, &key, FuriWaitForever) == FuriStatusOk) {
            furi_mutex_acquire(app->lock, FuriWaitForever);
            handle_key(app, key);
            furi_mutex_release(app->lock);
            view_port_update(viewport);
        }
    }
    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    storage_file_free(app->category_members);
    storage_file_free(app->category_index);
    storage_file_free(app->article);
    storage_file_free(app->index);
    storage_file_free(app->pointers);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_GUI);
    furi_message_queue_free(app->keys);
    furi_mutex_free(app->lock);
    free(app);
    return 0;
}
