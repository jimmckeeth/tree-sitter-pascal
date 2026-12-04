// External scanner for conditional compilation.
//
// Pascal code like
//
//     {$IFDEF FPC}
//     procedure Foo(X: Integer);
//     {$ELSE}
//     procedure Foo(X: Int64);
//     {$ENDIF}
//     begin ... end;
//
// is only valid one branch at a time. Parsing every branch as if it were
// active produces two headers for one body, and tree-sitter gives up on the
// whole routine. Instead, the first branch of each conditional is parsed as
// normal code and the remaining branches become a single `ppInactive` token:
//
//     {$IFDEF ...}   pp          (extra, from the grammar's own lexer)
//     ...            parsed normally
//     {$ELSE}        pp          (extra, from this scanner)
//     ...            ppInactive  (extra, from this scanner)
//     {$ENDIF}       pp          (extra, from the grammar's own lexer)
//
// One refinement: if the first branch holds no code at all (only comments, as
// when code has been commented out), the {$ELSE} branch is the one that
// matters, so it is parsed instead. The empty branch then becomes part of the
// opening directive's token.
//
// This works at any nesting depth: conditionals inside the active branch get
// the same treatment, and conditionals inside an inactive branch are skipped
// along with it, with nesting counted so the right {$ENDIF} ends it.
// Directive-like text inside comments and strings is ignored.
//
// Editors can still highlight inactive code: queries/injections.scm re-parses
// `ppInactive` as Pascal.

#include "tree_sitter/parser.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

enum TokenType {
  PP,          // shared with the grammar's `pp` rule; we only produce some directives
  PP_INACTIVE,
};

typedef struct {
  // Set after an {$ELSE} has been returned: the next token is the inactive text.
  bool inactive_pending;
} Scanner;

void *tree_sitter_pascal_external_scanner_create(void) { return calloc(1, sizeof(Scanner)); }

void tree_sitter_pascal_external_scanner_destroy(void *payload) { free(payload); }

unsigned tree_sitter_pascal_external_scanner_serialize(void *payload, char *buffer) {
  buffer[0] = ((Scanner *)payload)->inactive_pending ? 1 : 0;
  return 1;
}

void tree_sitter_pascal_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
  ((Scanner *)payload)->inactive_pending = length > 0 && buffer[0] == 1;
}

static inline void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

static inline bool is_space(int32_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f'; }

static inline int32_t lower(int32_t c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

static inline bool is_letter(int32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

typedef enum {
  DIRECTIVE_OTHER,
  DIRECTIVE_IF,    // $IF, $IFDEF, $IFNDEF, $IFOPT
  DIRECTIVE_ELSE,  // $ELSE, $ELSEIF
  DIRECTIVE_END,   // $ENDIF, $IFEND
} Directive;

// With the lexer just past "{$", reads the directive name and classifies it.
static Directive read_directive_name(TSLexer *lexer) {
  char name[8];
  unsigned len = 0;
  while (is_letter(lexer->lookahead)) {
    if (len < sizeof(name)) name[len] = (char)lower(lexer->lookahead);
    len++;
    advance(lexer);
  }
#define IS(word) (len == sizeof(word) - 1 && memcmp(name, word, len) == 0)
  if (IS("if") || IS("ifdef") || IS("ifndef") || IS("ifopt")) return DIRECTIVE_IF;
  if (IS("else") || IS("elseif")) return DIRECTIVE_ELSE;
  if (IS("endif") || IS("ifend")) return DIRECTIVE_END;
#undef IS
  return DIRECTIVE_OTHER;
}

// Consumes up to and including the closing '}' of a brace comment or directive.
static void skip_to_brace_end(TSLexer *lexer) {
  while (lexer->lookahead != '}' && !lexer->eof(lexer)) advance(lexer);
  if (lexer->lookahead == '}') advance(lexer);
}

// The text of the inactive branches, up to (not including) the {$ENDIF} that
// closes the conditional. Returns false if there is nothing to skip.
static bool scan_inactive(TSLexer *lexer) {
  unsigned depth = 0;
  bool has_content = false;

  while (is_space(lexer->lookahead)) lexer->advance(lexer, true);

  for (;;) {
    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return has_content;
    }
    int32_t c = lexer->lookahead;

    if (c == '{') {
      lexer->mark_end(lexer);  // in case this is the closing {$ENDIF}
      advance(lexer);
      if (lexer->lookahead == '$') {
        advance(lexer);
        Directive d = read_directive_name(lexer);
        if (d == DIRECTIVE_END) {
          if (depth == 0) return has_content;
          depth--;
        } else if (d == DIRECTIVE_IF) {
          depth++;
        }
      }
      skip_to_brace_end(lexer);
    } else if (c == '(') {
      advance(lexer);
      if (lexer->lookahead == '*') {  // (* comment *)
        advance(lexer);
        for (;;) {
          if (lexer->eof(lexer)) break;
          if (lexer->lookahead == '*') {
            advance(lexer);
            if (lexer->lookahead == ')') {
              advance(lexer);
              break;
            }
          } else {
            advance(lexer);
          }
        }
      }
    } else if (c == '/') {
      advance(lexer);
      if (lexer->lookahead == '/') {  // line comment
        while (lexer->lookahead != '\n' && !lexer->eof(lexer)) advance(lexer);
      }
    } else if (c == '\'') {  // string: a '}' or '{$' inside it means nothing
      advance(lexer);
      while (lexer->lookahead != '\'' && lexer->lookahead != '\n' && !lexer->eof(lexer)) advance(lexer);
      if (lexer->lookahead == '\'') advance(lexer);
    } else {
      advance(lexer);
    }
    has_content = true;
  }
}

// Skips whitespace and comments. Returns false if it stopped at anything else.
static bool skip_trivia(TSLexer *lexer) {
  for (;;) {
    int32_t c = lexer->lookahead;
    if (is_space(c)) {
      advance(lexer);
    } else if (c == '/') {
      advance(lexer);
      if (lexer->lookahead != '/') return false;
      while (lexer->lookahead != '\n' && !lexer->eof(lexer)) advance(lexer);
    } else if (c == '(') {
      advance(lexer);
      if (lexer->lookahead != '*') return false;
      advance(lexer);
      for (;;) {
        if (lexer->eof(lexer)) return true;
        int32_t d = lexer->lookahead;
        advance(lexer);
        if (d == '*' && lexer->lookahead == ')') {
          advance(lexer);
          break;
        }
      }
    } else if (c == '{') {
      return true;  // caller decides: comment or directive
    } else {
      return lexer->eof(lexer);
    }
  }
}

// With the lexer just past an {$IF...} directive: if the branch contains only
// comments up to a {$ELSE}/{$ELSEIF}, consume through that directive and
// return true. Anything else (code, a nested directive) returns false.
static bool empty_branch_then_else(TSLexer *lexer) {
  for (;;) {
    if (!skip_trivia(lexer) || lexer->eof(lexer)) return false;
    advance(lexer);  // '{'
    if (lexer->lookahead == '$') {
      advance(lexer);
      if (read_directive_name(lexer) != DIRECTIVE_ELSE) return false;
      skip_to_brace_end(lexer);
      return true;
    }
    skip_to_brace_end(lexer);  // a { comment }
  }
}

bool tree_sitter_pascal_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
  Scanner *scanner = (Scanner *)payload;

  if (scanner->inactive_pending && valid_symbols[PP_INACTIVE]) {
    scanner->inactive_pending = false;
    if (scan_inactive(lexer)) {
      lexer->result_symbol = PP_INACTIVE;
      return true;
    }
    return false;
  }

  if (!valid_symbols[PP]) return false;

  while (is_space(lexer->lookahead)) lexer->advance(lexer, true);
  if (lexer->lookahead != '{') return false;
  advance(lexer);
  if (lexer->lookahead != '$') return false;
  advance(lexer);
  switch (read_directive_name(lexer)) {
    case DIRECTIVE_ELSE:
      skip_to_brace_end(lexer);
      lexer->mark_end(lexer);
      lexer->result_symbol = PP;
      scanner->inactive_pending = true;
      return true;
    case DIRECTIVE_IF:
      // {$IFDEF X} <only comments> {$ELSE}: one token, so the else branch is parsed.
      skip_to_brace_end(lexer);
      if (!empty_branch_then_else(lexer)) return false;
      lexer->mark_end(lexer);
      lexer->result_symbol = PP;
      return true;
    default:
      return false;  // the grammar's own lexer takes it from here
  }
}
