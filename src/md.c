/*
 * MD4C: Markdown parser for C
 * (http://github.com/mity/md4c)
 *
 * Copyright (c) 2016-2020 Martin Mitas
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "membuf.h"

#include "md4c-html.h"
#include "md4c.h"



/* Global options.
 *
 * Dialecto GitHub: tablas, strikethrough, task lists y autolinks permisivos.
 * A proposito NO se activa MD_FLAG_LATEXMATHSPANS: head.html carga KaTeX con
 * auto-render, que busca los "$...$" en el texto ya renderizado. Si md4c se
 * los come primero, KaTeX no encuentra nada que renderizar. */
static unsigned parser_flags = MD_DIALECT_GITHUB;

#ifndef MD4C_USE_ASCII
static unsigned renderer_flags = MD_HTML_FLAG_DEBUG | MD_HTML_FLAG_SKIP_UTF8_BOM;
#else
static unsigned renderer_flags = MD_HTML_FLAG_DEBUG;
#endif

static void
process_output(const MD_CHAR* text, MD_SIZE size, void* userdata)
{
  membuf_append((struct membuffer*) userdata, text, size);
}


static struct membuffer process_file(FILE* in)
{
  size_t n;

  struct membuffer buf_in = {0};
  struct membuffer buf_out = {0};
  int ret = -1;

  membuf_init(&buf_in, 32 * 1024);

  /* Read the input file into a buffer. */
  while(1) {
      if(buf_in.size >= buf_in.asize)
          membuf_grow(&buf_in, buf_in.asize + buf_in.asize / 2);

      n = fread(buf_in.data + buf_in.size, 1, buf_in.asize - buf_in.size, in);
      if(n == 0)
          break;

      buf_in.size += n;
  }

  /* El size de entrada es una buena aproximación del size de salida. Se
   * reserva un poco más para almacenar el header y el footer. */
  membuf_init(&buf_out, (MD_SIZE)(buf_in.size + buf_in.size/8 + 64));

  /* Analizar el documento. Esto debería llamar a nuestro callback
   * proporcionado por la estructura md_renderer_t.
   */

  ret = md_html(buf_in.data, buf_in.size, process_output, (void*) &buf_out,
          parser_flags, renderer_flags);

  membuf_fini(&buf_in);

  if(ret != 0) {
      fprintf(stderr, "Parsing failed.\n");
      membuf_fini(&buf_out);
      buf_out.data = NULL;
      return buf_out;
  }

  /* md4c emite bytes crudos, sin terminador. Agregamos el NUL para que el
   * llamador pueda tratar buf_out.data como string ("%s"); si no, el printf
   * lee más allá del malloc hasta encontrar un cero por casualidad. */
  membuf_append(&buf_out, "", 1);

  return buf_out;
}



/* ---------------------------------------------------------------------------
 * IDs de encabezado
 *
 * md4c emite "<h2>Texto</h2>" sin id, así que los "#slug" que Obsidian escribe
 * en los índices no tienen a dónde saltar. Esta pasada reescribe cada
 * encabezado como "<h2 id="texto">Texto</h2>" con el mismo slug que genera
 * Obsidian: minúsculas, se descarta la puntuación ASCII, los espacios pasan a
 * "-" y lo que no es ASCII se copia crudo (así "Nº 42" queda "nº-42").
 * ------------------------------------------------------------------------- */

/* Slugs ya emitidos, en orden. Se guardan repetidos: la cantidad de copias
 * previas es justamente el sufijo que necesita el encabezado actual. */
struct slugset {
  char **v;
  size_t n, cap;
};

/* Registra el slug y retorna cuántas veces se había visto antes. */
static int slugset_add(struct slugset *set, const char *slug)
{
  size_t i;
  int seen = 0;

  for (i = 0; i < set->n; i++)
    if (strcmp(set->v[i], slug) == 0)
      seen++;

  if (set->n == set->cap) {
    size_t cap = set->cap ? set->cap * 2 : 32;
    char **v = realloc(set->v, cap * sizeof(*v));
    if (!v)
      return seen;    /* sin memoria: se pierde el dedup, no el documento */
    set->v = v;
    set->cap = cap;
  }

  set->v[set->n] = strdup(slug);
  if (set->v[set->n])
    set->n++;
  return seen;
}

static void slugset_fini(struct slugset *set)
{
  size_t i;
  for (i = 0; i < set->n; i++)
    free(set->v[i]);
  free(set->v);
}

/* Agrega un byte ya decodificado al slug, aplicando las reglas de filtrado. */
static void slug_put(struct membuffer *slug, unsigned char c)
{
  char out;

  if (c >= 0x80) {                      /* UTF-8: se copia tal cual */
    out = (char) c;
    membuf_append(slug, &out, 1);
    return;
  }

  if (c >= 'A' && c <= 'Z')
    c = (unsigned char)(c + 32);

  if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
    out = (char) c;
    membuf_append(slug, &out, 1);
    return;
  }

  /* Los espacios pasan a "-", pero nunca al principio. */
  if (c == ' ' || c == '\t' || c == '\n') {
    if (slug->size > 0) {
      out = '-';
      membuf_append(slug, &out, 1);
    }
    return;
  }

  /* Resto de la puntuación ASCII: se descarta. */
}

/* Texto plano del contenido de un encabezado: sin etiquetas internas y con las
 * entidades que escapa md4c ya decodificadas. Los espacios en blanco se
 * normalizan a un solo " " para que sirva tanto de slug como de <title>.
 *
 * Retorna un membuffer NUL-terminado que el llamador libera con membuf_fini().
 * Ojo: el resultado es texto plano, NO HTML — hay que escaparlo al emitirlo. */
static struct membuffer heading_text(const char *inner, size_t len)
{
  struct membuffer text;
  size_t i = 0;

  membuf_init(&text, len + 2);
  text.size = 0;

  while (i < len) {
    unsigned char c = (unsigned char) inner[i];
    char out;

    if (c == '<') {                     /* etiqueta interna: <code>, <em>... */
      while (i < len && inner[i] != '>')
        i++;
      if (i < len)
        i++;
      continue;
    }

    if (c == '&') {                     /* md4c escapa & < > " ' */
      size_t j = i + 1;
      size_t n;
      const char *e;
      char dec = 0;

      while (j < len && j < i + 12 && inner[j] != ';')
        j++;
      if (j >= len || inner[j] != ';') { /* "&" suelto */
        i++;
        continue;
      }

      e = inner + i + 1;
      n = (size_t)(j - i - 1);
      if      (n == 3 && memcmp(e, "amp",  3) == 0) dec = '&';
      else if (n == 2 && memcmp(e, "lt",   2) == 0) dec = '<';
      else if (n == 2 && memcmp(e, "gt",   2) == 0) dec = '>';
      else if (n == 4 && memcmp(e, "quot", 4) == 0) dec = '"';
      else if (n == 3 && memcmp(e, "#39",  3) == 0) dec = '\'';

      i = j + 1;
      if (dec) {
        membuf_append(&text, &dec, 1);
      }
      continue;                         /* entidad rara: se ignora */
    }

    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      /* Un solo espacio por racha, y ninguno al principio. */
      if (text.size > 0 && text.data[text.size - 1] != ' ') {
        out = ' ';
        membuf_append(&text, &out, 1);
      }
      i++;
      continue;
    }

    out = (char) c;
    membuf_append(&text, &out, 1);
    i++;
  }

  while (text.size > 0 && text.data[text.size - 1] == ' ')
    text.size--;

  membuf_append(&text, "", 1);
  return text;
}

/* Slug a partir del texto plano del encabezado. */
static struct membuffer slug_from_text(const char *text, size_t len)
{
  struct membuffer slug;
  size_t i = 0;

  membuf_init(&slug, len + 2);
  slug.size = 0;

  while (i < len) {
    unsigned char c = (unsigned char) text[i];

    /* Latin-1 en UTF-8: "À".."Þ" van 0x20 abajo para llegar a "à".."þ". El
     * 0x97 es "×", que no es letra y no tiene minúscula. */
    if (c == 0xC3 && i + 1 < len) {
      unsigned char d = (unsigned char) text[i + 1];
      if (d >= 0x80 && d <= 0x9E && d != 0x97)
        d = (unsigned char)(d + 0x20);
      slug_put(&slug, c);
      slug_put(&slug, d);
      i += 2;
      continue;
    }

    slug_put(&slug, c);
    i++;
  }

  while (slug.size > 0 && slug.data[slug.size - 1] == '-')
    slug.size--;

  membuf_append(&slug, "", 1);
  return slug;
}

/* Construye el slug a partir del HTML interno del encabezado. */
static struct membuffer heading_slug(const char *inner, size_t len)
{
  struct membuffer text = heading_text(inner, len);
  struct membuffer slug = slug_from_text(text.data, text.size - 1);

  membuf_fini(&text);
  return slug;
}

/* Reescribe "<hN>" como "<hN id="slug">". Retorna un membuffer NUL-terminado
 * con el HTML completo; el original queda intacto. */
static struct membuffer add_heading_ids(const char *html)
{
  struct membuffer out;
  struct slugset seen = {0};
  const char *p = html;
  size_t len = strlen(html);

  membuf_init(&out, len + len / 8 + 64);
  out.size = 0;

  while (*p) {
    const char *open = strstr(p, "<h");
    const char *inner, *close;
    struct membuffer slug;
    char endtag[8];
    char suffix[16];
    int level, dup;

    if (!open)
      break;

    /* md4c emite los encabezados sin atributos, así que "<hN>" es exacto.
     * Cualquier otra cosa ("<hr>", "<html>") se copia sin tocar. */
    level = open[2] - '0';
    if (level < 1 || level > 6 || open[3] != '>') {
      membuf_append(&out, p, (size_t)(open + 2 - p));
      p = open + 2;
      continue;
    }

    snprintf(endtag, sizeof(endtag), "</h%d", level);
    inner = open + 4;
    close = strstr(inner, endtag);
    if (!close)
      break;                            /* HTML truncado: se copia el resto */

    membuf_append(&out, p, (size_t)(open - p));

    slug = heading_slug(inner, (size_t)(close - inner));
    if (slug.data[0] == '\0') {
      membuf_append(&out, open, 4);     /* encabezado sin texto: se deja igual */
    } else {
      dup = slugset_add(&seen, slug.data);
      membuf_append(&out, "<h", 2);
      membuf_append(&out, open + 2, 1);
      membuf_append(&out, " id=\"", 5);
      membuf_append(&out, slug.data, strlen(slug.data));
      if (dup > 0) {
        int n = snprintf(suffix, sizeof(suffix), "-%d", dup);
        membuf_append(&out, suffix, (size_t) n);
      }
      membuf_append(&out, "\">", 2);
    }
    membuf_fini(&slug);

    /* El texto y el "</hN>" se copian en la vuelta siguiente. */
    p = inner;
  }

  membuf_append(&out, p, strlen(p) + 1);
  slugset_fini(&seen);
  return out;
}


/* Texto plano del primer <h1> del HTML, o NULL si no hay ninguno (o si está
 * vacío). Sirve de título de la página cuando el frontmatter no trae uno.
 *
 * Se corre sobre el HTML ya renderizado, así que acepta el "<h1 id=...>" que
 * deja add_heading_ids(). El string es del llamador: free(). */
char *md_first_h1(const char *html)
{
  const char *open, *inner, *close;
  struct membuffer text;

  if (!html)
    return NULL;

  for (open = strstr(html, "<h1"); open; open = strstr(open + 3, "<h1")) {
    if (open[3] == '>' || open[3] == ' ')
      break;                            /* descarta "<h10" y demás */
  }
  if (!open)
    return NULL;

  inner = strchr(open, '>');
  if (!inner)
    return NULL;
  inner++;

  close = strstr(inner, "</h1");
  if (!close)
    return NULL;

  text = heading_text(inner, (size_t)(close - inner));
  if (text.data[0] == '\0') {
    membuf_fini(&text);
    return NULL;
  }
  return text.data;
}


/* Recibe un archivo markdown abierto y retorna el código convertido a html.
 *
 * El string retornado está NUL-terminado y es propiedad del llamador: hay que
 * liberarlo con free(). Retorna NULL si el archivo es inválido o si el parseo
 * falló, así el caso de error no devuelve algo que no se puede liberar.
 */

char *md_to_html(FILE *file)
{
  struct membuffer ret = {0};
  struct membuffer with_ids;

  if (!file) {
    return NULL;
  }

  ret = process_file(file);
  if (!ret.data)
    return NULL;

  with_ids = add_heading_ids(ret.data);
  membuf_fini(&ret);
  return with_ids.data;
}
