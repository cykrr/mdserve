#include "md4c-html.h"
#include "md4c.h"
#include <stdio.h>

/* Retorna HTML NUL-terminado que el llamador debe free(), o NULL si falla. */
char *md_to_html(FILE *file);

/* Texto plano del primer <h1> del HTML renderizado, o NULL si no hay ninguno.
 * El llamador libera con free(). Es texto plano: hay que escaparlo al emitir. */
char *md_first_h1(const char *html);
