#include "builtins.h"
#include <stddef.h>
#include <string.h>

/* every built-in takes exactly one argument */
static const Builtin BUILTINS[] = {
        {"to_int", KUKU_FLOAT, KUKU_INT, "kuku_float_to_int"},
        {"to_int", KUKU_TEXT, KUKU_INT, "kuku_text_to_int"},
        {"to_float", KUKU_INT, KUKU_FLOAT, "kuku_int_to_float"},
        {"to_float", KUKU_TEXT, KUKU_FLOAT, "kuku_text_to_float"},
        {"to_text", KUKU_INT, KUKU_TEXT, "kuku_int_to_text"},
        {"to_text", KUKU_FLOAT, KUKU_TEXT, "kuku_float_to_text"},
        {"to_text", KUKU_BOOL, KUKU_TEXT, "kuku_bool_to_text"},
        {"to_text", KUKU_CHAR, KUKU_TEXT, "kuku_char_to_text"},
};

#define COUNT (sizeof(BUILTINS) / sizeof(BUILTINS[0]))

const Builtin *builtin_named(const char *name) {
	for (size_t i = 0; i < COUNT; i++)
		if (strcmp(BUILTINS[i].name, name) == 0)
			return &BUILTINS[i];
	return NULL;
}

const Builtin *builtin_for(const char *name, KukuType_t param) {
	for (size_t i = 0; i < COUNT; i++)
		if (BUILTINS[i].param == param &&
		    strcmp(BUILTINS[i].name, name) == 0)
			return &BUILTINS[i];
	return NULL;
}

int builtin_params(const char *name, KukuType_t *out, int max) {
	int n = 0;
	for (size_t i = 0; i < COUNT && n < max; i++)
		if (strcmp(BUILTINS[i].name, name) == 0)
			out[n++] = BUILTINS[i].param;
	return n;
}
