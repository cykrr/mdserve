#ifndef TEMPLATE_H
#define TEMPLATE_H

#include <stdio.h>

/* Marcador que se sustituye en head.html. */
#define TMPL_TITLE "{{title}}"

/* Título que se usa cuando la página no tiene uno propio (listados, 404). */
#define TMPL_TITLE_DEFAULT "notes"

/* Lee la plantilla completa y reemplaza cada "{{title}}" por title.
 *
 * title es TEXTO PLANO: viene del frontmatter, de un <h1> o de un nombre de
 * archivo, o sea que lo controla el autor de la nota. Se escapa acá, en un
 * único lugar, para que ningún llamador pueda meter markup en el <head>.
 * title == NULL o "" cae en TMPL_TITLE_DEFAULT.
 *
 * Retorna un string NUL-terminado que el llamador libera con free(), o NULL si
 * tmpl es NULL. No cierra el FILE*: eso es del llamador. */
char *tmpl_render(FILE *tmpl, const char *title);

#endif /* TEMPLATE_H */
