/* libFuzzer target for vparse.c; fuzz/run builds and runs it.
 *
 * The first byte of the input picks the options, the rest is parsed. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "vparse.h"

#define CHECK(X) do { if (!(X)) abort(); } while (0)

static void check_value(const char *s, size_t len)
{
    CHECK(strlen(s) == len);
}

static void check_name(const char *s)
{
    for (; *s; s++)
        CHECK(*s < 'A' || *s > 'Z');
}

static void check_card(const struct vparse_card *card, int depth)
{
    const struct vparse_entry *entry;
    const struct vparse_param *param;
    const struct vparse_list *item;

    CHECK(depth <= VPARSE_DEFAULT_MAX_DEPTH);
    if (card->type)
        check_name(card->type);
    for (entry = card->properties; entry; entry = entry->next) {
        check_name(entry->name);
        if (entry->group)
            check_name(entry->group);
        for (param = entry->params; param; param = param->next) {
            check_name(param->name);
            if (param->value)
                check_value(param->value, param->valuelen);
        }
        if (entry->multivalue) {
            for (item = entry->v.values; item; item = item->next)
                check_value(item->s, item->len);
        }
        else {
            check_value(entry->v.value, entry->valuelen);
        }
    }
    for (card = card->objects; card; card = card->next)
        check_card(card, depth + 1);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct vparse_state state;
    struct vparse_list **tail;
    struct vparse_errorpos pos;
    char *text;
    size_t len;
    int opts, r;

    if (!size)
        return 0;
    opts = data[0];

    /* a buffer of exactly the right size, so a read past the NUL is seen */
    text = malloc(size);
    CHECK(text);
    memcpy(text, data + 1, size - 1);
    text[size - 1] = '\0';
    len = strlen(text);

    memset(&state, 0, sizeof(state));
    state.base = text;
    state.barekeys = opts & 1;
    if (opts & 2) {
        tail = &state.multival;
        CHECK(!vparse_add_list(&tail, "n"));
        CHECK(!vparse_add_list(&tail, "adr"));
    }
    if (opts & 4) {
        tail = &state.multiparam;
        CHECK(!vparse_add_list(&tail, "type"));
    }

    r = vparse_parse(&state, opts & 8);
    if (r) {
        vparse_fillpos(&state, &pos);
        CHECK(pos.startpos <= pos.errorpos);
        CHECK(pos.errorpos <= len);
    }
    else {
        check_card(state.card, 0);
    }

    vparse_free(&state);
    free(text);
    return 0;
}
