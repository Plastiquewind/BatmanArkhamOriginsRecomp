/* Arkham Origins' UE3 object system, read from the host: the name table, the object array and the
 * reflection layout (header and property offsets), all found at runtime from known names and objects
 * instead of hard-coded addresses and offsets. Read only on the game thread while it owns the machine.
 *
 * Diagnosis: userdata/objprobe.txt, one command per line, re-read when the file changes:
 *   props <Class>               the class's properties with offsets and types (once)
 *   find <Class>                live instances of the class or its subclasses (once)
 *   watch <Class> <prop> ...    the listed properties of every live instance, logged when they change
 */
#include "host.h"
#include "origins_objects.h"
#include "input.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>

/* BatmanOrigins.exe's .data section (its virtual size: the zero-filled tail holds the engine's tables). */
#define DATA_START 0x017C0000u
#define DATA_END 0x03031BECu

static struct {
    uint32_t gnames;           /* TArray<FNameEntry*>: FName's table, found by discover_names */
    uint32_t text, flags;      /* FNameEntry: its characters, and the word whose bit 0 says UTF-16 */
    int state;                 /* 0 not yet, 1 ready, -1 failed for good */
    unsigned attempts;
    uint32_t objects, count;   /* GObjObjects data and count (refreshed on each use) */
    uint32_t array;            /* address of the GObjObjects TArray */
    uint32_t index, name, cls, outer;               /* UObject header */
    uint32_t next, super, children, offset, mask;   /* UField::Next, UStruct, UProperty, UBoolProperty */
    uint32_t class_class;
} ob;

static int rd32(uint32_t address, uint32_t *value)
{
    if (address < 0x10000u || address > UINT32_MAX - 3 || !void_vm_readable(address, 4)) return 0;
    *value = MEM32(address);
    return 1;
}

static uint32_t at(uint32_t address)
{
    uint32_t value = 0;
    (void)rd32(address, &value);
    return value;
}

/* The entry's characters: UTF-16 when bit 0 of its index word is set, else ANSI. */
int ob_name_text(uint32_t index, char *out, size_t size)
{
    uint32_t table, count, entry, flags = 0;
    if (!size) return 0;
    out[0] = 0;
    if (!ob.gnames || !rd32(ob.gnames, &table) || !rd32(ob.gnames + 4, &count) || index >= count ||
        !rd32(table + index * 4, &entry) || !entry || (ob.flags && !rd32(entry + ob.flags, &flags))) return 0;
    size_t n = 0;
    for (; n + 1 < size && n < 128; ++n) {
        uint32_t address = entry + ob.text + (uint32_t)n * ((flags & 1) ? 2u : 1u);
        if (!void_vm_readable(address, 2)) break;
        unsigned c = (flags & 1) ? MEM16(address) : MEM8(address);
        if (!c) break;
        out[n] = c < 128 ? (char)c : '?';
    }
    out[n] = 0;
    return n > 0;
}

static int name_is(uint32_t index, const char *expected)
{
    char text[130];
    return ob_name_text(index, text, sizeof text) && !strcmp(text, expected);
}

/* An object pointer: in the object array at its own index. */
static int is_object(uint32_t object)
{
    uint32_t index, slot;
    return object && rd32(object + ob.index, &index) && index < ob.count &&
        rd32(ob.objects + index * 4, &slot) && slot == object;
}

int ob_object_name(uint32_t object, char *out, size_t size)
{
    return ob.state == 1 && is_object(object) && ob_name_text(at(object + ob.name), out, size);
}

int ob_name_of(uint32_t object, const char *expected)
{
    return ob.state == 1 && is_object(object) && name_is(at(object + ob.name), expected);
}

uint32_t ob_class(uint32_t object) { return ob.state == 1 && is_object(object) ? at(object + ob.cls) : 0; }
uint32_t ob_outer(uint32_t object) { return ob.state == 1 && is_object(object) ? at(object + ob.outer) : 0; }

int ob_is_a(uint32_t cls, const char *expected)
{
    for (unsigned depth = 0; cls && depth < 64; ++depth) {
        if (ob_name_of(cls, expected)) return 1;
        uint32_t next = at(cls + ob.super);
        if (next == cls) return 0;
        cls = next;
    }
    return 0;
}

static int refresh(void)
{
    uint32_t data, count, max;
    if (!rd32(ob.array, &data) || !rd32(ob.array + 4, &count) || !rd32(ob.array + 8, &max) ||
        !count || count > max || max > 0x01000000u || !void_vm_readable(data, count * 4)) return 0;
    ob.objects = data; ob.count = count;
    return 1;
}

uint32_t ob_object_count(void) { return ob.state == 1 && refresh() ? ob.count : 0; }
uint32_t ob_object_at(uint32_t index) { return index < ob.count ? at(ob.objects + index * 4) : 0; }

/* The first object in the array with this name (and, when given, this class name). */
uint32_t ob_find(const char *name, const char *class_name)
{
    if (!ob_object_count()) return 0;
    for (uint32_t i = 0; i < ob.count; ++i) {
        uint32_t object = at(ob.objects + i * 4);
        if (!object || !name_is(at(object + ob.name), name)) continue;
        if (!class_name || ob_name_of(at(object + ob.cls), class_name)) return object;
    }
    return 0;
}

uint32_t ob_property(uint32_t cls, const char *name)
{
    if (ob.state != 1) return 0;
    for (unsigned depth = 0; cls && depth < 64; ++depth) {
        uint32_t field = at(cls + ob.children);
        for (unsigned budget = 0; field && budget < 4096; ++budget) {
            if (ob_name_of(field, name)) return field;
            field = at(field + ob.next);
        }
        uint32_t next = at(cls + ob.super);
        if (next == cls) break;
        cls = next;
    }
    return 0;
}

uint32_t ob_property_offset(uint32_t property)
{ return property && void_vm_readable(property + ob.offset, 2) ? MEM16(property + ob.offset) : 0xFFFFFFFFu; }
uint32_t ob_bool_mask(uint32_t property) { return property ? at(property + ob.mask) : 0; }

/* A bool property's value on an object: 1, 0, or -1 when unreadable. */
int ob_read_bool(uint32_t object, uint32_t property)
{
    uint32_t offset = ob_property_offset(property), mask = ob_bool_mask(property), value;
    if (!property || !mask || offset > 0x10000u || !rd32(object + offset, &value)) return -1;
    return (value & mask) != 0;
}

/* An ANSI string at an address. */
static int ansi_is(uint32_t address, const char *expected)
{
    size_t length = strlen(expected) + 1;
    if (address < 0x10000u || !void_vm_readable(address, (uint32_t)length)) return 0;
    for (size_t i = 0; i < length; ++i) if (MEM8(address + (uint32_t)i) != (uint8_t)expected[i]) return 0;
    return 1;
}

/* The name table: a TArray in .data whose entries 0 and 1 are the engine's first hard-coded names, None and
 * ByteProperty (UnNames.h), at one text offset. The index word before the text holds index << 1 (bit 0: UTF-16). */
static int discover_names(void)
{
    for (uint32_t a = DATA_START; a + 12 <= DATA_END; a += 4) {
        uint32_t data = at(a), count = at(a + 4), max = at(a + 8), first, second;
        if (count < 1000 || count > max || max > 0x01000000u || !data || !void_vm_readable(data, 8)) continue;
        first = at(data); second = at(data + 4);
        if (!first || !second) continue;
        for (uint32_t text = 4; text <= 0x20; text += 4) {
            if (!ansi_is(first + text, "None") || !ansi_is(second + text, "ByteProperty")) continue;
            ob.gnames = a; ob.text = text;
            ob.flags = text >= 8 && (at(second + text - 8) >> 1) == 1 ? text - 8 : 0;
            void_log("[objects] names %08X (%u) text+%X index+%X", a, count, text, ob.flags);
            return 1;
        }
    }
    return 0;
}

/* Discovery. The object array: a TArray in .data whose entries hold their own index at one header
 * offset. Then name/class/outer from the Core package's own objects, and the reflection layout from
 * class Object's properties, whose offsets are the header offsets just found. */
static int discover(void)
{
    uint32_t names, name_count;
    if (!ob.gnames && !discover_names()) return 0;
    if (!rd32(ob.gnames, &names) || !rd32(ob.gnames + 4, &name_count) || name_count < 1000) return 0;
    for (uint32_t a = DATA_START; a + 12 <= DATA_END; a += 4) {
        uint32_t data = at(a), count = at(a + 4), max = at(a + 8);
        if (count < 20000 || count > max || max > 0x01000000u || !data || !void_vm_readable(data, count * 4)) continue;
        for (uint32_t off = 4; off <= 0x40; off += 4) {
            int good = 1;
            for (uint32_t i = 1; i <= 64 && good; ++i) {
                uint32_t object = at(data + i * 4), value;
                good = object && rd32(object + off, &value) && value == i;
            }
            if (!good) continue;
            ob.array = a; ob.objects = data; ob.count = count; ob.index = off;
            goto found_array;
        }
    }
    return 0;
found_array:
    /* Name: the offset at which some early object is named "Object" and another "Core". */
    for (uint32_t i = 0; i < 4; ++i) {
        uint32_t object = at(ob.objects + i * 4), w[20];
        for (int k = 0; k < 20; ++k) w[k] = at(object + 4 * k);
        void_log("[objects] object %u %08X: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X",
                 i, object, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13],
                 w[14], w[15], w[16], w[17], w[18], w[19]);
    }
    for (uint32_t off = 0; off <= 0x40; off += 4) {
        int object = 0, core = 0;
        if (off == ob.index) continue;
        for (uint32_t i = 0; i < 4096 && i < ob.count; ++i) {
            uint32_t index;
            if (!rd32(at(ob.objects + i * 4) + off, &index) || index >= name_count) continue;
            object |= name_is(index, "Object"); core |= name_is(index, "Core");
        }
        if (object && core) { ob.name = off; break; }
    }
    if (!ob.name) return -1;
    uint32_t object_class = 0;
    for (uint32_t i = 0; i < 4096 && i < ob.count && !object_class; ++i) {
        uint32_t object = at(ob.objects + i * 4);
        if (name_is(at(object + ob.name), "Object")) object_class = object;
    }
    /* Class: an offset whose value is an object named "Class" for class Object (its class is Class). */
    for (uint32_t off = 0; off <= 0x40 && !ob.cls; off += 4) {
        uint32_t cls = at(object_class + off);
        if (off != ob.index && off != ob.name && is_object(cls) && name_is(at(cls + ob.name), "Class") &&
            at(cls + off) == cls) ob.cls = off;
    }
    /* Outer: class Object's outer is the package Core. */
    for (uint32_t off = 0; off <= 0x40 && !ob.outer; off += 4) {
        uint32_t outer = at(object_class + off);
        if (off != ob.cls && is_object(outer) && name_is(at(outer + ob.name), "Core")) ob.outer = off;
    }
    if (!ob.cls || !ob.outer) return -1;
    ob.class_class = at(object_class + ob.cls);
    /* Children and Next: a chain of fields on class Object holding both "Outer" and "Class". */
    for (uint32_t ch = 0x30; ch <= 0x90 && !ob.children; ch += 4) {
        uint32_t first = at(object_class + ch);
        if (!is_object(first)) continue;
        for (uint32_t nx = 0x20; nx <= 0x50 && !ob.children; nx += 4) {
            if (nx == ob.index || nx == ob.name || nx == ob.cls || nx == ob.outer) continue;
            uint32_t field = first;
            int outer = 0, klass = 0;
            for (unsigned n = 0; field && n < 256 && is_object(field); ++n, field = at(field + nx)) {
                uint32_t type = at(at(field + ob.cls) + ob.name);
                outer |= name_is(at(field + ob.name), "Outer") && name_is(type, "ObjectProperty");
                klass |= name_is(at(field + ob.name), "Class") && (name_is(type, "ClassProperty") || name_is(type, "ObjectProperty"));
            }
            if (outer && klass) { ob.children = ch; ob.next = nx; }
        }
    }
    if (!ob.children) return -1;
    uint32_t outer_property = 0, class_property = 0, field = at(object_class + ob.children);
    for (unsigned n = 0; field && n < 256; ++n, field = at(field + ob.next)) {
        uint32_t type = at(at(field + ob.cls) + ob.name);
        if (name_is(at(field + ob.name), "Outer") && name_is(type, "ObjectProperty")) outer_property = field;
        if (name_is(at(field + ob.name), "Class") && !name_is(type, "Function")) class_property = field;
    }
    void_log("[objects] next+%X: Outer %08X Class %08X", ob.next, outer_property, class_property);
    for (uint32_t k = 0; k < 2; ++k) {
        uint32_t object = k ? class_property : outer_property, w[32];
        for (int j = 0; j < 32; ++j) w[j] = at(object + 4 * j);
        void_log("[objects] %s: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X "
                 "%08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X", k ? "Class" : "Outer",
                 w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15],
                 w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23], w[24], w[25], w[26], w[27], w[28], w[29], w[30], w[31]);
    }
    /* UProperty::Offset is a 16-bit field here (the Outer property: 0x18 in the high half of +3C). */
    for (uint32_t off = ob.next + 4; off <= 0x90 && !ob.offset; off += 2)
        if (MEM16(outer_property + off) == ob.outer && MEM16(class_property + off) == ob.cls) ob.offset = off;
    if (!ob.offset) return -1;
    /* Super: class Class's super chain reaches class Object. */
    for (uint32_t off = ob.next + 4; off <= 0x90 && !ob.super; off += 4) {
        if (off == ob.children) continue;
        uint32_t cls = ob.class_class;
        for (unsigned depth = 0; depth < 4; ++depth) {
            cls = at(cls + off);
            if (cls == object_class) { ob.super = off; break; }
            if (!is_object(cls)) break;
        }
    }
    /* Bool mask: the first word after the offset that is a single bit on every BoolProperty sampled. */
    uint32_t bools[64], nbools = 0;
    for (uint32_t i = 0; i < ob.count && nbools < 64; ++i) {
        uint32_t property = at(ob.objects + i * 4);
        if (is_object(property) && name_is(at(at(property + ob.cls) + ob.name), "BoolProperty")) bools[nbools++] = property;
    }
    for (uint32_t off = (ob.offset + 4) & ~3u; nbools && off <= ob.offset + 0x80 && !ob.mask; off += 4) {
        uint32_t good = 0;
        for (uint32_t k = 0; k < nbools; ++k) { uint32_t m = at(bools[k] + off); good += m && !(m & (m - 1)); }
        if (good * 10 >= nbools * 9) ob.mask = off;
    }
    if (nbools) {
        uint32_t w[40];
        for (int j = 0; j < 40; ++j) w[j] = at(bools[0] + 4 * j);
        void_log("[objects] bool %u: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X "
                 "%08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X", nbools,
                 w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15],
                 w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23], w[24], w[25], w[26], w[27], w[28], w[29], w[30], w[31],
                 w[32], w[33], w[34], w[35], w[36], w[37], w[38], w[39]);
    }
    void_log("[objects] objects %08X (%u) index+%X name+%X class+%X outer+%X next+%X super+%X children+%X offset+%X mask+%X",
             ob.array, ob.count, ob.index, ob.name, ob.cls, ob.outer, ob.next, ob.super, ob.children, ob.offset, ob.mask);
    return ob.super && ob.mask ? 1 : -1;
}

int ob_ready(void)
{
    if (ob.state) return ob.state == 1 && refresh();
    /* Before the engine has made its objects the scan finds nothing; retry for a while. */
    if (ob.attempts++ % 32) return 0;
    int result = discover();
    if (result == 1) ob.state = 1;
    else if (result < 0 || ob.attempts > 32u * 600u) {
        ob.state = -1;
        void_log("[objects] object layout not found (index+%X name+%X class+%X outer+%X children+%X offset+%X)",
                 ob.index, ob.name, ob.cls, ob.outer, ob.children, ob.offset);
    }
    return ob.state == 1;
}

/* ------------------------------------------------------------------ probe */
static char probe_lines[16][256];
static int probe_count;
static uint8_t probe_once[16];
static time_t probe_mtime;
static uint64_t probe_checked, probe_watched;
static char watch_last[16][64][96];
static uint32_t watch_object[16][64];

static void probe_reload(void)
{
    char path[1100];
    struct stat st;
    snprintf(path, sizeof path, "%s/objprobe.txt", void_data_dir());
    if (stat(path, &st) || st.st_mtime == probe_mtime) return;
    probe_mtime = st.st_mtime;
    FILE *file = fopen(path, "r");
    if (!file) return;
    probe_count = 0;
    while (probe_count < 16 && fgets(probe_lines[probe_count], sizeof probe_lines[0], file)) {
        char *line = probe_lines[probe_count];
        line[strcspn(line, "\r\n#")] = 0;
        if (*line) probe_once[probe_count++] = 0;
    }
    fclose(file);
    memset(watch_last, 0, sizeof watch_last);
    memset(watch_object, 0, sizeof watch_object);
    void_log("[objects] probe: %d commands", probe_count);
}

static const char *type_of(uint32_t property, char *out, size_t size)
{
    if (!ob_object_name(ob_class(property), out, size)) snprintf(out, size, "?");
    return out;
}

static void value_text(uint32_t object, uint32_t property, char *out, size_t size)
{
    char type[64], name[96];
    uint32_t offset = ob_property_offset(property), value;
    type_of(property, type, sizeof type);
    if (offset > 0x10000u || !rd32(object + offset, &value)) { snprintf(out, size, "?"); return; }
    if (!strcmp(type, "BoolProperty")) snprintf(out, size, "%d", ob_read_bool(object, property));
    else if (!strcmp(type, "ByteProperty")) snprintf(out, size, "%u", value & 0xFF);
    else if (!strcmp(type, "FloatProperty")) { float f; memcpy(&f, &value, 4); snprintf(out, size, "%g", f); }
    else if (!strcmp(type, "NameProperty")) { ob_name_text(value, name, sizeof name); snprintf(out, size, "'%s'", name); }
    else if (!strcmp(type, "ObjectProperty") || !strcmp(type, "ClassProperty") || !strcmp(type, "ComponentProperty")) {
        if (!value) snprintf(out, size, "None");
        else if (ob_object_name(value, name, sizeof name)) snprintf(out, size, "%s", name);
        else snprintf(out, size, "%08X", value);
    } else if (!strcmp(type, "ArrayProperty")) snprintf(out, size, "[%u]", at(object + offset + 4));
    else snprintf(out, size, "%08X", value);
}

static int live(uint32_t object)
{
    char name[96];
    return ob_object_name(object, name, sizeof name) && strncmp(name, "Default__", 9);
}

static void probe_run(int line, int periodic)
{
    char copy[256], *words[12];
    int n = 0;
    snprintf(copy, sizeof copy, "%s", probe_lines[line]);
    for (char *word = strtok(copy, " \t"); word && n < 12; word = strtok(NULL, " \t")) words[n++] = word;
    if (n < 2) return;
    int watch = !strcmp(words[0], "watch");
    if (watch != periodic || (!watch && probe_once[line])) return;
    probe_once[line] = 1;
    uint32_t cls = ob_find(words[1], "Class");
    if (!cls) { if (!watch) void_log("[objects] %s: no class %s", words[0], words[1]); return; }
    char name[96], type[64], text[96], outer[96];
    if (!strcmp(words[0], "props")) {
        for (uint32_t c = cls; c; c = at(c + ob.super)) {
            ob_object_name(c, name, sizeof name);
            void_log("[objects] class %s", name);
            for (uint32_t f = at(c + ob.children); f; f = at(f + ob.next)) {
                ob_object_name(f, name, sizeof name); type_of(f, type, sizeof type);
                if (strcmp(type, "Function") && strcmp(type, "State") && strcmp(type, "Const") && strcmp(type, "Enum") &&
                    strcmp(type, "ScriptStruct"))
                    void_log("[objects]   +%04X %s %s mask %X", ob_property_offset(f), type, name,
                             !strcmp(type, "BoolProperty") ? ob_bool_mask(f) : 0);
            }
            if (at(c + ob.super) == c) break;
        }
        return;
    }
    uint32_t properties[10] = {0};
    for (int i = 2; i < n; ++i) properties[i - 2] = ob_property(cls, words[i]);
    int slot = 0;
    for (uint32_t i = 0; i < ob.count && slot < 64; ++i) {
        uint32_t object = at(ob.objects + i * 4);
        if (!live(object) || !ob_is_a(ob_class(object), words[1])) continue;
        ob_object_name(object, name, sizeof name);
        ob_object_name(ob_class(object), type, sizeof type);
        if (!ob_object_name(ob_outer(object), outer, sizeof outer)) snprintf(outer, sizeof outer, "-");
        if (!watch) { void_log("[objects] %s %s %08X class %s outer %s", words[1], name, object, type, outer); ++slot; continue; }
        char line_text[600];
        int length = snprintf(line_text, sizeof line_text, "%s", "");
        for (int p = 0; p < n - 2 && length < (int)sizeof line_text - 100; ++p) {
            if (!properties[p]) snprintf(text, sizeof text, "(none)");
            else value_text(object, properties[p], text, sizeof text);
            length += snprintf(line_text + length, sizeof line_text - length, " %s=%s", words[p + 2], text);
        }
        uint32_t hash = 2166136261u;
        for (const char *c = line_text; *c; ++c) hash = (hash ^ (uint8_t)*c) * 16777619u;
        char key[96];
        snprintf(key, sizeof key, "%08X", hash);
        if (watch_object[line][slot] != object || strcmp(watch_last[line][slot], key)) {
            watch_object[line][slot] = object;
            snprintf(watch_last[line][slot], sizeof watch_last[0][0], "%s", key);
            void_log("[objects] %s %s (%s):%s", words[1], name, type, line_text);
        }
        ++slot;
    }
}

void ob_probe_tick(void)
{
    uint64_t now = void_monotonic_ns();
    if (now - probe_checked > UINT64_C(1000000000)) { probe_checked = now; probe_reload(); }
    if (!probe_count || !ob_ready()) return;
    for (int i = 0; i < probe_count; ++i) probe_run(i, 0);
    if (now - probe_watched > UINT64_C(250000000)) {
        probe_watched = now;
        for (int i = 0; i < probe_count; ++i) probe_run(i, 1);
    }
}

/* ------------------------------------------------------------- gameplay state
 * Whether the player is in control of Batman (or another playable character), for the touch pad
 * (GameActivity.nativeTouchPadState). Gameplay: a player controller with a pawn, no focusable
 * Scaleform menu open, the world not paused, no Bink movie, and either not in cinematic mode or a
 * Kismet help prompt asking for input (tutorials run inside cinematic mode and wait for buttons). */
static struct {
    int resolved;
    uint32_t pc_class, gfx_class, world_class, front_class, kismet_class, back_class, controller_class, ui_class;
    uint32_t pawn, cinematic, cinematic_mask, bink, bink_mask, hud_prompt, from_kismet, minigame;
    uint32_t open, open_mask, focus, focus_mask, pauser;
    uint32_t pc, movies[48], worlds[16];
    int movie_count, world_count;
    uint64_t polled, scanned;
} gp;
static int gameplay_state = OB_STATE_UNKNOWN;

static int class_chain_has(uint32_t cls, uint32_t wanted)
{
    for (unsigned depth = 0; cls && depth < 64; ++depth) {
        if (cls == wanted) return 1;
        uint32_t next = at(cls + ob.super);
        if (next == cls) return 0;
        cls = next;
    }
    return 0;
}

static int instance_of(uint32_t object, uint32_t cls)
{
    char name[16];
    return cls && is_object(object) && class_chain_has(at(object + ob.cls), cls) &&
        ob_name_text(at(object + ob.name), name, sizeof name) && strncmp(name, "Default__", 9);
}

static int gp_resolve(void)
{
    uint32_t pc = ob_find("RPlayerController", "Class"), gfx = ob_find("GFxMoviePlayer", "Class");
    uint32_t world = ob_find("WorldInfo", "Class"), prompt = ob_find("RHUDPrompt", "Class");
    if (!pc || !gfx || !world || !prompt) return 0;   /* not loaded yet */
    uint32_t p_pawn = ob_property(pc, "Pawn"), p_cine = ob_property(pc, "bCinematicMode"),
        p_bink = ob_property(pc, "bInBink"), p_prompt = ob_property(pc, "HUDPrompt"),
        p_kismet = ob_property(prompt, "FromKismet"), p_open = ob_property(gfx, "bMovieIsOpen"),
        p_focus = ob_property(gfx, "bAllowFocus"), p_pauser = ob_property(world, "Pauser");
    if (!p_pawn || !p_cine || !p_prompt || !p_kismet || !p_open || !p_focus || !p_pauser) {
        void_log("[objects] gameplay: missing properties %X %X %X %X %X %X %X %X", p_pawn, p_cine, p_bink, p_prompt,
                 p_kismet, p_open, p_focus, p_pauser);
        return -1;
    }
    gp.pc_class = pc; gp.gfx_class = gfx; gp.world_class = world;
    gp.front_class = ob_find("RGFxMovieFrontMost", "Class");   /* the prompt bar, the saving icon, fades */
    gp.kismet_class = ob_find("RGFxMovieKismetBase", "Class");   /* screens a level opens (a new gadget) */
    /* Map, WayneTech, database, most wanted... (Back in play): MGFxMovieController* in this game. */
    gp.back_class = ob_find("RGFxMovieBackScreen", "Class");
    gp.controller_class = ob_find("MGFxMovieController", "Class");
    gp.ui_class = ob_find("RGFxMovieUI", "Class");   /* the front end's and the pause menu's screens */
    gp.pawn = ob_property_offset(p_pawn);
    gp.cinematic = ob_property_offset(p_cine); gp.cinematic_mask = ob_bool_mask(p_cine);
    /* Optional: Arkham Origins' controller has no bInBink (a Bink movie is then not told apart). */
    gp.bink = p_bink ? ob_property_offset(p_bink) : 0; gp.bink_mask = p_bink ? ob_bool_mask(p_bink) : 0;
    gp.hud_prompt = ob_property_offset(p_prompt); gp.from_kismet = ob_property_offset(p_kismet);
    gp.open = ob_property_offset(p_open); gp.open_mask = ob_bool_mask(p_open);
    gp.focus = ob_property_offset(p_focus); gp.focus_mask = ob_bool_mask(p_focus);
    gp.pauser = ob_property_offset(p_pauser);
    uint32_t p_minigame = ob_property(pc, "MinigameMovie");   /* optional: the sequencer's movie while it runs */
    gp.minigame = p_minigame ? ob_property_offset(p_minigame) : 0;
    void_log("[objects] gameplay: Pawn+%X bCinematicMode+%X/%X bInBink+%X/%X HUDPrompt+%X FromKismet+%X "
             "bMovieIsOpen+%X/%X bAllowFocus+%X/%X Pauser+%X MinigameMovie+%X", gp.pawn, gp.cinematic, gp.cinematic_mask, gp.bink,
             gp.bink_mask, gp.hud_prompt, gp.from_kismet, gp.open, gp.open_mask, gp.focus, gp.focus_mask, gp.pauser,
             gp.minigame);
    return 1;
}

/* What each class is to the scan (1 controller, 2 movie, 3 world info, 4 none), by class pointer:
 * a few thousand classes against ~115k objects keeps the pass to one hash lookup per object. */
static struct { uint32_t cls; uint8_t kind; } gp_kinds[8192];

static int gp_kind(uint32_t cls)
{
    uint32_t slot = (cls >> 2) * 2654435761u >> 19;
    for (unsigned probe = 0; probe < 8192; ++probe, slot = (slot + 1) & 8191) {
        if (gp_kinds[slot].cls == cls) return gp_kinds[slot].kind;
        if (gp_kinds[slot].cls) continue;
        int kind = class_chain_has(cls, gp.pc_class) ? 1 : class_chain_has(cls, gp.gfx_class) ? 2 :
            class_chain_has(cls, gp.world_class) ? 3 : 4;
        gp_kinds[slot].cls = cls; gp_kinds[slot].kind = (uint8_t)kind;
        return kind;
    }
    memset(gp_kinds, 0, sizeof gp_kinds);   /* full: start over */
    return 4;
}

/* The player controller, the Scaleform movies and the world infos, found by one pass over the objects. */
static void gp_scan_pass(void)
{
    gp.pc = 0; gp.movie_count = gp.world_count = 0;
    uint32_t count = ob_object_count();
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t object = at(ob.objects + i * 4), cls;
        if (!object || !rd32(object + ob.cls, &cls) || !cls) continue;
        int kind = gp_kind(cls), pc = kind == 1, movie = kind == 2, world = kind == 3;
        if ((!pc && !movie && !world) || !instance_of(object, cls)) continue;
        if (pc && !gp.pc) gp.pc = object;
        else if (movie && gp.movie_count < 48) gp.movies[gp.movie_count++] = object;
        else if (world && gp.world_count < 16) gp.worlds[gp.world_count++] = object;
    }
}

/* A map load frees the old map's classes and loads the new map's, and a new class may take the address of one
 * the cache knows as another kind (the front end's screens come back where the level's actors were): a new player
 * controller, which each map load brings, starts the cache over. */
static void gp_scan(void)
{
    static uint32_t last_pc;
    gp_scan_pass();
    if (gp.pc != last_pc) {
        memset(gp_kinds, 0, sizeof gp_kinds);
        gp_scan_pass();
        last_pc = gp.pc;
    }
}

static int flag(uint32_t object, uint32_t offset, uint32_t mask)
{
    uint32_t value;
    return rd32(object + offset, &value) && (value & mask);
}

static int is_back_screen(uint32_t movie)
{
    uint32_t cls = at(movie + ob.cls);
    return (gp.back_class && class_chain_has(cls, gp.back_class)) ||
        (gp.controller_class && class_chain_has(cls, gp.controller_class));
}

static int world_paused(void)
{
    for (int i = 0; i < gp.world_count; ++i)
        if (instance_of(gp.worlds[i], gp.world_class) && at(gp.worlds[i] + gp.pauser)) return 1;
    return 0;
}

int ob_gameplay_state(void) { return __atomic_load_n(&gameplay_state, __ATOMIC_ACQUIRE); }

void ob_gameplay_tick(void)
{
    uint64_t now = void_monotonic_ns();
    if (now - gp.polled < UINT64_C(100000000)) return;
    gp.polled = now;
    int state = OB_STATE_UNKNOWN;
    uint32_t menu_movie = 0;   /* the focused movie that makes this a menu, named in the log */
    int back_screen = 0;   /* the back screen holds the focus: it pauses the world but is not a menu */
    if (gp.resolved >= 0 && ob_ready()) {
        if (!gp.resolved) gp.resolved = gp_resolve();
        if (gp.resolved == 1) {
            /* Objects come and go with map loads: rescan every 2 s (0.5 s outside play, where menus open and
             * close), or at once when the controller is gone. */
            int playing = gameplay_state > 0 && (gameplay_state & OB_STATE_GAMEPLAY);
            if (now - gp.scanned > (playing ? UINT64_C(2000000000) : UINT64_C(500000000)) ||
                !instance_of(gp.pc, gp.pc_class)) {
                gp.scanned = now; gp_scan();
            }
            /* The world pauses when the back screen or the pause menu opens, with a new movie: look for it at
             * once, or the touch pad would hide until the next scan because of the pause alone. */
            static int was_paused;
            int paused = world_paused();
            if (paused && !was_paused && gp.scanned != now) { gp.scanned = now; gp_scan(); }
            was_paused = paused;
            state = 0;
            if (!instance_of(gp.pc, gp.pc_class)) state |= OB_STATE_NO_PLAYER;
            else {
                if (!at(gp.pc + gp.pawn)) state |= OB_STATE_NO_PLAYER;
                if (gp.bink_mask && flag(gp.pc, gp.bink, gp.bink_mask)) state |= OB_STATE_MOVIE;
                /* The cryptographic sequencer (RGFxMovieResonatorMinigame): the controller holds its movie
                 * while it runs and drops it after. The movie never takes the focus, so it is play. */
                uint32_t minigame = gp.minigame ? at(gp.pc + gp.minigame) : 0;
                if (minigame && instance_of(minigame, gp.gfx_class) && flag(minigame, gp.open, gp.open_mask))
                    state |= OB_STATE_MINIGAME;
                if (flag(gp.pc, gp.cinematic, gp.cinematic_mask)) {
                    uint32_t prompt = at(gp.pc + gp.hud_prompt);
                    state |= is_object(prompt) && at(prompt + gp.from_kismet) ? OB_STATE_PROMPT : OB_STATE_CINEMATIC;
                }
            }
            for (int i = 0; i < gp.movie_count; ++i)
                if (instance_of(gp.movies[i], gp.gfx_class) && flag(gp.movies[i], gp.open, gp.open_mask) &&
                    flag(gp.movies[i], gp.focus, gp.focus_mask)) {
                    menu_movie = gp.movies[i];
                    /* A screen a level opens (a new gadget: "Continue (A)") waits for the pad's buttons, not
                     * the mouse: it is play, so the touch pad stays. The front end's screens are RGFxMovieUI_*
                     * and the pause menu also pauses the world. */
                    if (gp.kismet_class && class_chain_has(at(menu_movie + ob.cls), gp.kismet_class)) continue;
                    /* The back screen (map, Enigma, WayneTech, Riddler wheel puzzles) is driven by the pad's
                     * buttons, some of which the mouse cannot reach (stick clicks turn the wheels, the triggers
                     * zoom the map): the touch pad stays there. Only the front end and the pause menu hide it. */
                    if (is_back_screen(menu_movie)) { back_screen = 1; continue; }
                    state |= OB_STATE_MENU;
                    break;
                }
            /* Between two front-end screens one may be open without the focus (the storage check): still a menu,
             * so the touch pad does not flash up. */
            for (int i = 0; i < gp.movie_count && !(state & OB_STATE_MENU) && gp.ui_class; ++i)
                if (instance_of(gp.movies[i], gp.gfx_class) && flag(gp.movies[i], gp.open, gp.open_mask) &&
                    class_chain_has(at(gp.movies[i] + ob.cls), gp.ui_class)) {
                    menu_movie = gp.movies[i];
                    state |= OB_STATE_MENU;
                }
            if (paused && !back_screen) state |= OB_STATE_PAUSED;
            /* The back screen has no camera: its right stick turns the Riddler wheels (Enigma) and scrolls, held
             * like a stick, so the touch pad's right side becomes a floating stick there, as in the sequencer. */
            if (back_screen) state |= OB_STATE_MINIGAME;
        }
    }
    if (state >= 0 && !(state & ~(OB_STATE_PROMPT | OB_STATE_MINIGAME))) state |= OB_STATE_GAMEPLAY;
    /* Which movie holds the focus, by class and name: in-game screens (a new gadget) are told apart from the
     * front end and the pause menu by it. */
    static uint32_t logged_movie;
    if (menu_movie != logged_movie) {
        logged_movie = menu_movie;
        char movie[64] = "", movie_class[64] = "", parents[256] = "", parent[64];
        if (menu_movie) {
            ob_object_name(menu_movie, movie, sizeof movie);
            ob_object_name(ob_class(menu_movie), movie_class, sizeof movie_class);
            size_t length = 0;
            for (uint32_t c = at(ob_class(menu_movie) + ob.super); c && c != gp.gfx_class && length < sizeof parents - 70;
                 c = at(c + ob.super)) {
                if (!ob_object_name(c, parent, sizeof parent)) break;
                length += snprintf(parents + length, sizeof parents - length, " < %s", parent);
            }
            void_log("[objects] focused movie %s %s%s", movie_class, movie, parents);
        }
    }
    int before = __atomic_exchange_n(&gameplay_state, state, __ATOMIC_ACQ_REL);
    if (before != state) {
        static const char *const names[] = {"gameplay", "prompt", "no-player", "movie", "cinematic", "menu", "paused",
                                              "minigame"};
        char text[128] = "unknown";
        if (state >= 0) {
            int length = 0;
            text[0] = 0;
            for (int bit = 0; bit < 8; ++bit)
                if (state & (1 << bit)) length += snprintf(text + length, sizeof text - length, " %s", names[bit]);
        }
        void_log("[objects] state%s%s", state >= 0 ? "" : " ", text);
    }
}
