/* template.c — sustitución de "{{title}}" en head.html.
 *
 * mdserve y mdbuild comparten las plantillas pero no el destino: uno escribe a
 * un chunk de mongoose y el otro a un FILE*. Por eso esto devuelve el HTML ya
 * armado en memoria y cada programa lo vuelca como le corresponde.
 */

#include <stdlib.h>
#include <string.h>

#include "membuf.h"
#include "template.h"

/* El título termina dentro de <title>, o sea en contexto de texto HTML. Se
 * escapan también las comillas por si algún día el marcador se usa en un
 * atributo (og:title, por ejemplo). */
static void esc_append(struct membuffer *buf, const char *s)
{
  for (; *s; s++) {
    switch (*s) {
      case '<':  membuf_append(buf, "&lt;",   4); break;
      case '>':  membuf_append(buf, "&gt;",   4); break;
      case '&':  membuf_append(buf, "&amp;",  5); break;
      case '"':  membuf_append(buf, "&quot;", 6); break;
      case '\'': membuf_append(buf, "&#39;",  5); break;
      default:   membuf_append(buf, s, 1);        break;
    }
  }
}

char *tmpl_render(FILE *tmpl, const char *title)
{
  struct membuffer raw, out;
  const char *p;
  const char *hit;
  size_t n;

  if (!tmpl)
    return NULL;

  if (!title || !title[0])
    title = TMPL_TITLE_DEFAULT;

  membuf_init(&raw, 8192);
  while (1) {
    if (raw.size >= raw.asize)
      membuf_grow(&raw, raw.asize + raw.asize / 2);
    n = fread(raw.data + raw.size, 1, raw.asize - raw.size, tmpl);
    if (n == 0)
      break;
    raw.size += n;
  }
  membuf_append(&raw, "", 1);

  membuf_init(&out, raw.size + strlen(title) + 64);
  out.size = 0;

  p = raw.data;
  while ((hit = strstr(p, TMPL_TITLE)) != NULL) {
    membuf_append(&out, p, (size_t)(hit - p));
    esc_append(&out, title);
    p = hit + strlen(TMPL_TITLE);
  }
  membuf_append(&out, p, strlen(p) + 1);

  membuf_fini(&raw);
  return out.data;
}
