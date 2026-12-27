/*
 * emitter.c, LibYAML emitter binding for Lua
 * Written by Gary V. Vaughan, 2013
 *
 * Copyright (C) 2013-2026 Gary V. Vaughan
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "lyaml.h"


typedef struct {
   yaml_emitter_t   emitter;

   /* output accumulator */
   lua_State	   *outputL;
   luaL_Buffer	    yamlbuff;

   /* error handling */
   lua_State	   *errL;
   luaL_Buffer	    errbuff;
   int		    error;
} lyaml_emitter;


/* Record an error message.  Only the first one counts, because the emitter
   is unusable after it.  FMT can use ARG once, and has to limit its length
   to fit into LUAL_BUFFERSIZE. */
static void
add_error (lyaml_emitter *emitter, const char *fmt, const char *arg)
{
   if (emitter->error == 0)
   {
      char *buf = luaL_prepbuffer (&emitter->errbuff);
      luaL_addsize (&emitter->errbuff, sprintf (buf, fmt, arg));
   }
   emitter->error++;
}


/* With the event table on the top of the stack, set *V to the string at K,
   or to NULL if there is none, and *LEN to its length unless LEN is NULL.
   The string is kept on the stack, below the event table, so that it is not
   garbage collected while the event is emitted. */
static void
get_string (lua_State *L, lyaml_emitter *emitter, const char *k,
            const char **v, size_t *len)
{
   lua_pushstring (L, k);
   lua_rawget     (L, -2);
   *v = lua_tolstring (L, -1, len);
   if (*v == NULL && !lua_isnil (L, -1))
      add_error (emitter, "%s must be a string", k);
   lua_insert (L, -2);
}

/* As above, for the unsigned strings of libYAML. */
static yaml_char_t *
get_yaml_string (lua_State *L, lyaml_emitter *emitter, const char *k)
{
   const char *v;

   get_string (L, emitter, k, &v, NULL);
   return (yaml_char_t *) v;
}


/* With a tag_directives item on the top of the stack, return the string at
   K.  It is not garbage collected as long as the item is not. */
static yaml_char_t *
get_directive_string (lua_State *L, const char *k)
{
   yaml_char_t *v = NULL;

   lua_pushstring (L, k);
   lua_rawget     (L, -2);
   if (lua_type (L, -1) == LUA_TSTRING)
      v = (yaml_char_t *) lua_tostring (L, -1);
   lua_pop (L, 1);
   return v;
}


/* Emit a STREAM_START event. */
static int
emit_STREAM_START (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   yaml_encoding_t yaml_encoding;
   const char *encoding;

   get_string (L, emitter, "encoding", &encoding, NULL);

#define MENTRY(_s) (STREQ (encoding, #_s)) { yaml_encoding = YAML_##_s##_ENCODING; }
   if (encoding == NULL) { yaml_encoding = YAML_ANY_ENCODING; } else
   if MENTRY( UTF8	) else
   if MENTRY( UTF16LE	) else
   if MENTRY( UTF16BE	) else
   {
      add_error (emitter, "invalid stream encoding '%.100s'", encoding);
   }
#undef MENTRY

   if (emitter->error != 0)
     return 0;

   if (!yaml_stream_start_event_initialize (&event, yaml_encoding))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a STREAM_END event. */
static int
emit_STREAM_END (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   if (!yaml_stream_end_event_initialize (&event))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a DOCUMENT_START event. */
static int
emit_DOCUMENT_START (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   yaml_version_directive_t version_directive, *Pversion_directive = NULL;
   yaml_tag_directive_t *tag_directives_start = NULL, *tag_directives_end = NULL;
   int implicit = 0;

   RAWGET_PUSHTABLE ("version_directive");
   if (lua_type (L, -1) == LUA_TTABLE)
   {
      RAWGETS_INTEGER (version_directive.major, "major");
      if (lua_isnil (L, -1))
         add_error (emitter, "version_directive missing key '%s'", "major");
      lua_pop (L, 1);	/* pop major */

      RAWGETS_INTEGER (version_directive.minor, "minor");
      if (lua_isnil (L, -1))
         add_error (emitter, "version_directive missing key '%s'", "minor");
      lua_pop (L, 1);	/* pop minor */

      Pversion_directive = &version_directive;
   }
   lua_pop (L, 1);		/* pop version_directive rawget */

   RAWGET_PUSHTABLE ("tag_directives");
   if (lua_type (L, -1) == LUA_TTABLE)
   {
      size_t i, n = lua_objlen (L, -1);

      if (n > 0)
      {
         /* As a userdatum, the array cannot leak. */
         tag_directives_start = (yaml_tag_directive_t *)
            lua_newuserdata (L, n * sizeof (yaml_tag_directive_t));
         lua_insert (L, -3);	/* keep it below the event table */
      }
      tag_directives_end = tag_directives_start;

      for (i = 1; i <= n && emitter->error == 0; i++)
      {
         lua_rawgeti (L, -1, (int) i);
         if (lua_type (L, -1) != LUA_TTABLE)
            add_error (emitter, "%s item must be a table", "tag_directives");
         else
         {
            tag_directives_end->handle = get_directive_string (L, "handle");
            if (tag_directives_end->handle == NULL)
               add_error (emitter, "tag_directives item missing key '%s'", "handle");

            tag_directives_end->prefix = get_directive_string (L, "prefix");
            if (tag_directives_end->prefix == NULL)
               add_error (emitter, "tag_directives item missing key '%s'", "prefix");

            tag_directives_end += 1;
         }
         lua_pop (L, 1);	/* pop tag_directives item */
      }
   }
   lua_pop (L, 1);	/* pop lua_rawget "tag_directives" result */

   RAWGET_BOOLEAN (implicit);

   if (emitter->error != 0)
      return 0;

   if (!yaml_document_start_event_initialize (&event, Pversion_directive,
          tag_directives_start, tag_directives_end, implicit))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a DOCUMENT_END event. */
static int
emit_DOCUMENT_END (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   int implicit = 0;

   RAWGET_BOOLEAN (implicit);

   if (!yaml_document_end_event_initialize (&event, implicit))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a MAPPING_START event. */
static int
emit_MAPPING_START (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   yaml_mapping_style_t yaml_style;
   yaml_char_t *anchor, *tag;
   int implicit = 1;
   const char *style;

   get_string (L, emitter, "style", &style, NULL);

#define MENTRY(_s) (STREQ (style, #_s)) { yaml_style = YAML_##_s##_MAPPING_STYLE; }
   if (style == NULL) { yaml_style = YAML_ANY_MAPPING_STYLE; } else
   if MENTRY( BLOCK	) else
   if MENTRY( FLOW	) else
   {
      add_error (emitter, "invalid mapping style '%.100s'", style);
   }
#undef MENTRY

   anchor = get_yaml_string (L, emitter, "anchor");
   tag    = get_yaml_string (L, emitter, "tag");
   RAWGET_BOOLEAN (implicit);

   if (emitter->error != 0)
      return 0;

   if (!yaml_mapping_start_event_initialize (&event, anchor, tag, implicit, yaml_style))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a MAPPING_END event. */
static int
emit_MAPPING_END (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   if (!yaml_mapping_end_event_initialize (&event))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a SEQUENCE_START event. */
static int
emit_SEQUENCE_START (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   yaml_sequence_style_t yaml_style;
   yaml_char_t *anchor, *tag;
   int implicit = 1;
   const char *style;

   get_string (L, emitter, "style", &style, NULL);

#define MENTRY(_s) (STREQ (style, #_s)) { yaml_style = YAML_##_s##_SEQUENCE_STYLE; }
   if (style == NULL) { yaml_style = YAML_ANY_SEQUENCE_STYLE; } else
   if MENTRY( BLOCK	) else
   if MENTRY( FLOW	) else
   {
      add_error (emitter, "invalid sequence style '%.100s'", style);
   }
#undef MENTRY

   anchor = get_yaml_string (L, emitter, "anchor");
   tag    = get_yaml_string (L, emitter, "tag");
   RAWGET_BOOLEAN (implicit);

   if (emitter->error != 0)
      return 0;

   if (!yaml_sequence_start_event_initialize (&event, anchor, tag, implicit, yaml_style))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a SEQUENCE_END event. */
static int
emit_SEQUENCE_END (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   if (!yaml_sequence_end_event_initialize (&event))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit a SCALAR event. */
static int
emit_SCALAR (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   yaml_scalar_style_t yaml_style;
   yaml_char_t *anchor, *tag;
   int plain_implicit = 1, quoted_implicit = 1;
   const char *style, *value;
   size_t length;

   get_string (L, emitter, "style", &style, NULL);

#define MENTRY(_s) (STREQ (style, #_s)) { yaml_style = YAML_##_s##_SCALAR_STYLE; }
   if (style == NULL) { yaml_style = YAML_ANY_SCALAR_STYLE; } else
   if MENTRY( PLAIN		) else
   if MENTRY( SINGLE_QUOTED	) else
   if MENTRY( DOUBLE_QUOTED	) else
   if MENTRY( LITERAL		) else
   if MENTRY( FOLDED		) else
   {
      add_error (emitter, "invalid scalar style '%.100s'", style);
   }
#undef MENTRY

   anchor = get_yaml_string (L, emitter, "anchor");
   tag    = get_yaml_string (L, emitter, "tag");
   get_string (L, emitter, "value", &value, &length);
   if (value == NULL)
      add_error (emitter, "SCALAR event missing key '%s'", "value");
   RAWGET_BOOLEAN (plain_implicit);
   RAWGET_BOOLEAN (quoted_implicit);

   if (emitter->error != 0)
      return 0;

   if (!yaml_scalar_event_initialize (&event, anchor, tag,
          (yaml_char_t *) value, (int) length, plain_implicit, quoted_implicit, yaml_style))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Emit an ALIAS event. */
static int
emit_ALIAS (lua_State *L, lyaml_emitter *emitter)
{
   yaml_event_t event;
   yaml_char_t *anchor;

   anchor = get_yaml_string (L, emitter, "anchor");
   if (anchor == NULL)
      add_error (emitter, "ALIAS event missing key '%s'", "anchor");

   if (emitter->error != 0)
      return 0;

   if (!yaml_alias_event_initialize (&event, anchor))
      return 0;
   return yaml_emitter_emit (&emitter->emitter, &event);
}


/* Push `false, "error message"`.  The message stays on the errL stack, so
   that every call after the first error can report it again. */
static int
push_error (lua_State *L, lyaml_emitter *emitter)
{
   lua_pushboolean (L, 0);
   lua_pushvalue (emitter->errL, -1);
   lua_xmove (emitter->errL, L, 1);
   return 2;
}


static int
emit (lua_State *L)
{
   lyaml_emitter *emitter;
   int yaml_ok = 0;
   int finalize = 0;

   luaL_argcheck (L, lua_istable (L, 1), 1, "expected table");
   luaL_argcheck (L, lua_istable (L, -1), lua_gettop (L), "expected table");

   emitter = (lyaml_emitter *) lua_touserdata (L, lua_upvalueindex (1));

   /* An emitter cannot continue after an error, and errbuff is already
      finished, so do not touch either of them again. */
   if (emitter->error != 0)
      return push_error (L, emitter);

   {
     const char *type;

     get_string (L, emitter, "type", &type, NULL);

     if (type == NULL)
     {
        add_error (emitter, "no %s field in event table", "type");
     }
#define MENTRY(_s) (STREQ (type, #_s)) { yaml_ok = emit_##_s (L, emitter); }
     /* Minimize comparisons by putting more common types earlier. */
     else if MENTRY( SCALAR		)
     else if MENTRY( MAPPING_START	)
     else if MENTRY( MAPPING_END	)
     else if MENTRY( SEQUENCE_START	)
     else if MENTRY( SEQUENCE_END	)
     else if MENTRY( DOCUMENT_START	)
     else if MENTRY( DOCUMENT_END	)
     else if MENTRY( STREAM_START	)
     else if MENTRY( STREAM_END		)
     else if MENTRY( ALIAS		)
#undef MENTRY
     else
     {
        add_error (emitter, "invalid event type '%.100s'", type);
     }

     /* If the stream has finished, finalize the YAML output. */
     if (type && STREQ (type, "STREAM_END"))
       finalize = 1;

     /* LibYAML does not say why it could not initialize an event. */
     if (!emitter->error && !yaml_ok && emitter->emitter.error == YAML_NO_ERROR)
     {
        add_error (emitter, "invalid %s event: not valid UTF-8, or out of memory",
                   type);
     }
   }

   /* Copy any yaml_emitter_t errors into the error buffer. */
   if (!emitter->error && !yaml_ok)
   {
      if (emitter->emitter.problem)
        add_error (emitter, "%.400s", emitter->emitter.problem);
      else
        add_error (emitter, "%s", "LibYAML call failed");
   }

   /* Report errors back to the caller as `false, "error message"`. */
   if (emitter->error != 0)
   {
      luaL_pushresult (&emitter->errbuff);
      return push_error (L, emitter);
   }

   /* Return `true, "YAML string"` after accepting a STREAM_END event. */
   if (finalize)
   {
      lua_pushboolean (L, 1);
      luaL_pushresult (&emitter->yamlbuff);
      lua_xmove (emitter->outputL, L, 1);
      return 2;
   }

   /* Otherwise, just report success to the caller as `true`. */
   lua_pushboolean (L, 1);
   return 1;
}


static int
append_output (void *arg, unsigned char *buff, size_t len)
{
   lyaml_emitter *emitter = (lyaml_emitter *) arg;
   luaL_addlstring (&emitter->yamlbuff, (char *) buff, len);
   return 1;
}


static int
emitter_gc (lua_State *L)
{
   lyaml_emitter *emitter = (lyaml_emitter *) lua_touserdata (L, 1);

   if (emitter)
      yaml_emitter_delete (&emitter->emitter);

   return 0;
}


int
Pemitter (lua_State *L)
{
   lyaml_emitter *emitter;

   lua_newtable (L);	/* object table */

   /* Create a user datum to store the emitter. */
   emitter = (lyaml_emitter *) lua_newuserdata (L, sizeof (*emitter));
   emitter->error = 0;

   /* Initialize the emitter. */
   if (!yaml_emitter_initialize (&emitter->emitter))
   {
      if (!emitter->emitter.problem)
         emitter->emitter.problem = "cannot initialize emitter";
      return luaL_error (L, "%s", emitter->emitter.problem);
   }
   yaml_emitter_set_unicode (&emitter->emitter, 1);
   yaml_emitter_set_width   (&emitter->emitter, 2);
   yaml_emitter_set_output  (&emitter->emitter, &append_output, emitter);

   /* Set it's metatable, and ensure it is garbage collected properly. */
   luaL_newmetatable (L, "lyaml.emitter");
   lua_pushcfunction (L, emitter_gc);
   lua_setfield      (L, -2, "__gc");
   lua_setmetatable  (L, -2);

   /* Create a separate thread to collect error messages. */
   emitter->errL = lua_newthread (L);
   luaL_buffinit (emitter->errL, &emitter->errbuff);

   /* Create a thread for the YAML buffer. */
   emitter->outputL = lua_newthread (L);
   luaL_buffinit (emitter->outputL, &emitter->yamlbuff);

   /* Set the emit method of object as a closure over the user datum, and
      return the whole object.  The threads are upvalues, too, so that they
      are not garbage collected as long as the emit method is in use. */
   lua_pushcclosure (L, emit, 3);
   lua_setfield (L, -2, "emit");

   return 1;
}
