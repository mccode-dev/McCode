/*******************************************************************************
*
* McStas/McXtrace, neutron ray-tracing package
*         Copyright (C) 1997-2007, All rights reserved
*         Risoe National Laboratory, Roskilde, Denmark
*         Institut Laue Langevin, Grenoble, France
*
* Kernel: instrument.y
*
* %Identification
* Written by: K.N.
* Date: Jul  1, 1997
* Origin: Risoe
* Release: McStas X.Y.Z
* Version: $Revision$
*
* Bison parser for instrument definition files.
*
* Overview:
*   main() (at the end of this file) parses the command line, opens the .instr
*   file and calls yyparse() once. The grammar actions build an in-memory
*   model (see mccode.h): one struct instr_def (instrument_definition) holding
*   the instrument parameters, code blocks and the ordered list of
*   struct comp_inst (component instances). Each instance points to a shared
*   struct comp_def (component class) read from its .comp file. Finally
*   cogen() (cogen.c) writes the whole model out as one C file.
*
*   Component definitions are loaded on demand: when an instance names a
*   component class not yet known, read_component() pushes the .comp file on
*   the lexer and calls yyparse() RECURSIVELY from inside the grammar action.
*   This is why the parser must be pure (api.pure) and why every parse starts
*   with a synthetic token, TOK_GENERAL (instrument) or TOK_RESTRICTED
*   (component file), see rule `main'.
*
*   Global parse state lives in file-scope variables declared after the
*   grammar (comp_instances, previous_comp, myself_comp, ...). Positions for
*   messages come from the lexer (instr_current_filename/_line).
*
* $Id$
*
*******************************************************************************/

// C declarations
%{
#define _GNU_SOURCE
#include <math.h>
#include <string.h>
#include <stdio.h>
int yylex(void *yylval);

#include "mccode.h"

#define YYERROR_VERBOSE 1
#define YYDEBUG 1

// On Windows and using cl.exe, avoid
// unistd.h and map popen/pclose to fallback _ versions
#ifdef _WIN32
#ifdef _MSC_EXTENSIONS
#define YY_NO_UNISTD_H
#define popen _popen
#define pclose _pclose
#endif
#else
#include <sys/stat.h> /* chmod, for SHELL %{ %} in TRACE */
#endif

// target definitions
// default is to generate C
#ifndef GENERATE_C
#ifndef GENERATE_PY
#define GENERATE_C
#endif
#endif

#ifdef  GENERATE_C
#define GENERATE_LANG "C"
#define GENERATE_EXT  ".c"
#endif

#ifdef  GENERATE_PY
#define GENERATE_LANG "Python"
#define GENERATE_EXT  "_generated.py"
#endif

%}

%{
/* Already typedef'ed in mccode.h:         */
/* typedef struct List_header * List;      */
/* typedef struct Symbol_table * Symtab;   */
/* typedef struct instr_def * instr_ptr_t; */
int yylex(void *yylval);
int yyerror(const char *s);
List list_cat(List, List);
Symtab symtab_cat(Symtab, Symtab);
void run_command_to_add_search_dir(char * input);
int metadata_construct_table(instr_ptr_t, List);
static List instrument_metadata = NULL; /* instrument-level METADATA, incl. %include-d */
void metadata_assign_from_definition(List metadata);
void metadata_assign_from_instance(List metadata);
static void dependency_add(char *s);
static struct code_block *codeblock_present(struct code_block *cb, struct code_block *own);

%}

// Bison declarations

/* Need a pure parser to allow for recursive calls when autoloading component
   definitions. */
// TODO: Select either a) or b) below depending on bison version
// a) bison v < 3
// %pure-parser
// b) bison v >= 3
%define api.pure
%define parse.trace

/*******************************************************************************
* Type definition for semantic values.
*******************************************************************************/

%union {
  char *number;
  char *string;
  struct code_block       *ccode;         /* User-supplied C code block */
  CExp                     exp;           /* Expression datatype (for arguments) */
  int                      linenum;       /* Starting line number for code block */
  Coords_exp               coords;        /* Coordinates for location or rotation */
  List                     formals;       /* List of formal parameters */
  List                     iformals;      /* List of formal instrument parameters */
  List                     comp_iformals; /* List of formal comp. input parameters */
  struct instr_formal     *iformal;       /* Single formal instrument parameter */
  struct comp_iformal     *cformal;       /* Single formal component input parameter */
  Symtab                   actuals;       /* Values for formal parameters */
  struct {List def, set, out; } parms;    /* Parameter lists */
  struct instr_def        *instrument;    /* Instrument definition */
  struct comp_inst        *instance;      /* Component instance */
  struct comp_place        place;         /* Component place */
  struct comp_orientation  ori;           /* Component orientation */
  struct group_inst       *groupinst;     /* group instances */
  struct jump_struct      *jump;          /* jumps structures */
  List                     jumps;
  struct jump_condition    jumpcondition;
  struct jump_name         jumpname;
  struct metadata_struct   *metadatum;       /* one metadatum structure */
  List                     metadata;      /* list of metadatum structures */
}

%token TOK_RESTRICTED TOK_GENERAL

%token TOK_ABSOLUTE   "ABSOLUTE"
%token TOK_AT         "AT"
%token TOK_COMPONENT  "COMPONENT"
%token TOK_DECLARE    "DECLARE"
%token TOK_USERVARS   "USERVARS"
%token TOK_DEFINE     "DEFINE"
%token TOK_DEFINITION "DEFINITION"
%token TOK_END        "END"
%token TOK_FINALLY    "FINALLY"
%token TOK_INITIALISE "INITIALISE"
%token TOK_INSTRUMENT "INSTRUMENT"
%token TOK_DISPLAY    "DISPLAY" /* same as MCDISPLAY */
%token TOK_PRIVATE    "PRIVATE" /* same as OUTPUT PARAMETERS */
%token TOK_PARAMETERS "PARAMETERS"
%token TOK_RELATIVE   "RELATIVE"
%token TOK_ROTATED    "ROTATED"
%token TOK_PREVIOUS   "PREVIOUS"
%token TOK_SETTING    "SETTING"
%token TOK_STATE      "STATE"
%token TOK_POL        "POLARISATION"
%token TOK_TRACE      "TRACE"
%token TOK_SHARE      "SHARE"
%token TOK_EXTEND     "EXTEND"
%token TOK_GROUP      "GROUP"   /* extended McCode grammar */
%token TOK_SAVE       "SAVE"
%token TOK_JUMP       "JUMP"    /* extended McCode grammar */
%token TOK_WHEN       "WHEN"    /* extended McCode grammar */
%token TOK_NEXT       "NEXT"    /* extended McCode grammar */
%token TOK_ITERATE    "ITERATE" /* extended McCode grammar */
%token TOK_MYSELF     "MYSELF"  /* extended McCode grammar */
%token TOK_INHERIT    "INHERIT" /* extended McCode COMP grammar */
%token TOK_COPY       "COPY"    /* extended McCode INSTRUMENT grammar */
%token TOK_SPLIT      "SPLIT"   /* extended McCode grammar */
%token TOK_REMOVABLE  "REMOVABLE" /* extended McCode grammar with include */
%token TOK_CPUONLY    "CPU"   /* extended McStas grammar with GPU-CPU support */
%token TOK_NOACC      "NOACC"
%token TOK_DEPENDENCY "DEPENDENCY"
%token TOK_SHELL      "SHELL" /* pre-cogen commands */
%token TOK_SEARCH     "SEARCH" /* Additonal include directory for instrument/component file(s) */
%token TOK_METADATA   "METADATA"

/*******************************************************************************
* Declarations of terminals and nonterminals.
*******************************************************************************/

%token <string> TOK_ID    /* Note: returns new str_dup()'ed copy each time. */
%token <string> TOK_STRING
%token <number> TOK_NUMBER
%token <string> TOK_CTOK
%token <linenum> TOK_CODE_START
%token TOK_CODE_END
%token <string> TOK_CODE_LINE
%token TOK_INVALID

%type <instance> component compref reference instref
%type <groupinst> groupdef groupref
%type <ccode>   code codeblock comp_share comp_uservars comp_declare comp_initialize comp_trace extend comp_save comp_finally comp_display
%type <ccode>   comp_share_inherit_extend comp_decl_inherit_extend comp_uservars_inherit_extend comp_init_inherit_extend comp_trace_inherit_extend comp_save_inherit_extend comp_finally_inherit_extend comp_display_inherit_extend
%type <coords>  coords
%type <exp>     exp topexp topatexp genexp genatexp when split
%type <actuals> actuallist actuals actuals1
%type <comp_iformals> comp_iformallist comp_iformals comp_iformals1
%type <cformal> comp_iformal
%type <formals> def_par set_par out_par
%type <iformals> instrpar_list instr_formals instr_formals1
%type <iformal> instr_formal
%type <parms>   parameters
%type <place>   place
%type <ori>     orientation
%type <string>  instname
%type <metadatum> metadatum
%type <string> metaword
%type <metadata> metadata metadata1
%type <jump>    jump
%type <jumps>   jumps jumps1
%type <jumpname> jumpname
%type <jumpcondition> jumpcondition
%type <linenum> removable
%type <linenum> cpuonly
%type <linenum> noacc

// ---------------------------------------------------------------------------
// Grammar rules

%%

/* Entry point. The first token is injected by the lexer (instrument.l):
   - TOK_GENERAL:    a .instr file, optionally preceded by inline component
                     definitions, then the DEFINE INSTRUMENT block;
   - TOK_RESTRICTED: an autoloaded .comp file with exactly one definition. */
main:     TOK_GENERAL compdefs instrument
    | TOK_RESTRICTED compdef
;

/* COMPONENT grammar ************************************************************* */

compdefs:   /* empty */
    | compdefs compdef
;

//          $1        $2         $3     $4         $5       $6    $7         $8    $9    $10      $11     $12        $13   $14  $15     $16     $17
compdef:    "DEFINE" "COMPONENT" TOK_ID parameters metadata shell dependency noacc comp_share comp_uservars comp_declare comp_initialize comp_trace comp_save comp_finally comp_display "END"
      {
        struct comp_def *c;
        palloc(c);
        c->name = $3;
        c->source = str_quote(instr_current_filename);
        c->def_par = $4.def;
        c->set_par = $4.set;
        c->out_par = $4.out;
        c->metadata = list_create();
        if (list_len($5)) {
          metadata_assign_from_definition($5);
          list_cat(c->metadata, $5);
        }
        c->flag_noacc   = $8;
        c->share_code   = $9;
        c->uservar_code = $10;
        c->decl_code    = $11;
        c->init_code    = $12;
        c->trace_code   = $13;
        c->save_code    = $14;
        c->finally_code = $15;
        c->display_code = $16;
        c->flag_defined_structure=0;
        c->flag_defined_share=0;
        c->flag_defined_init=0;
        c->flag_defined_save=0;
        c->flag_defined_finally=0;
        c->flag_defined_display=0;
        c->flag_defined_trace=0;
        c->counter_instances=0;

        /* Check definition and setting params for uniqueness */
        check_comp_formals(c->def_par, c->set_par, c->name);
        /* Put component definition in table. */
        symtab_add(read_components, c->name, c);
        if (verbose) fprintf(stderr, "Embedding component %s from file %s\n", c->name, c->source);
      }
// $1       $2         $3     $4     $5     $6         $7       $8    $9        $10    $11   $12      $13     $14        $15   $16  $17     $18     $19
| "DEFINE" "COMPONENT" TOK_ID "INHERIT" TOK_ID parameters metadata shell dependency noacc comp_share comp_uservars comp_declare comp_initialize comp_trace comp_save comp_finally comp_display "END"
      {
        /* inherit from another comp, and initiate it with given blocks */
        /* all redefined blocks override */
        /* Parameter lists are parent + child, concatenated. A code section
           the child does not write is taken from the parent; a section the
           child writes, even an empty one, replaces the parent's (as in
           mccode-antlr). codeblock_present() marks written sections. */
        struct comp_def *def;
        def = read_component($5);
        if (def) {
          struct comp_def *c;
          palloc(c);
          c->name = $3;
          c->source = str_quote(instr_current_filename);
          /* only catenate if defined as non empty  */
          c->def_par   = list_create(); list_cat(c->def_par, def->def_par);
          if (list_len($6.def)) list_cat(c->def_par,$6.def);

          c->set_par   = list_create(); list_cat(c->set_par, def->set_par);
          if (list_len($6.set)) list_cat(c->set_par,$6.set);

          c->out_par   = list_create(); list_cat(c->out_par, def->out_par);
          if (list_len($6.out)) list_cat(c->out_par,$6.out);

          c->metadata = list_create(); if (list_len(def->metadata)) list_cat(c->metadata, def->metadata);
          if (list_len($7)) list_cat(c->metadata, $7);

          c->flag_noacc = $10;
	  
          c->share_code   = ($11->linenum > 0 ? $11 : def->share_code);
          c->uservar_code = ($12->linenum > 0 ? $12 : def->uservar_code);
          c->decl_code    = ($13->linenum > 0 ? $13 : def->decl_code);
          c->init_code    = ($14->linenum > 0 ? $14 : def->init_code);
          c->trace_code   = ($15->linenum > 0 ? $15 : def->trace_code);
          c->save_code    = ($16->linenum > 0 ? $16 : def->save_code);
          c->finally_code = ($17->linenum > 0 ? $17 : def->finally_code);
          c->display_code = ($18->linenum > 0 ? $18 : def->display_code);

          /* Check definition and setting params for uniqueness */
          check_comp_formals(c->def_par, c->set_par, c->name);
          /* Put component definition in table. */
          symtab_add(read_components, c->name, c);
          if (verbose) fprintf(stderr, "Embedding component %s from file %s\n", c->name, c->source);
        }

      }
;

/* Component code sections all follow the same pattern:

     <SECTION> [codeblock] { INHERIT <comp> | EXTEND codeblock }*

   - INHERIT <comp> appends that component's same section,
   - EXTEND %{...%} appends one more code block,
   - the result is one merged struct code_block, in source order.
   - there is no implicit parent: EXTEND only appends to what the section
     lists itself; use INHERIT <comp> to include another component's code.
   A section that is written at all, even as an empty %{ %} block, is marked
   present (linenum > 0, see codeblock_present); an absent section keeps
   linenum -1. DEFINE COMPONENT X INHERIT Y relies on that distinction.
   The *_inherit_extend rules are right-recursive: $3 is "the rest of the chain". */

/* SHARE component block included once. */
comp_share: /* empty */
      {
        $$ = codeblock_new();
      }
    | "SHARE" codeblock comp_share_inherit_extend
      {
        struct code_block *cb;
        cb = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
    | "SHARE" comp_share_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
;

comp_share_inherit_extend: /* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_share_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->share_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_share_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;

comp_trace: /* empty */
      {
        $$ = codeblock_new();
      }
    | "TRACE" codeblock comp_trace_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
    | "TRACE" comp_trace_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
;

comp_trace_inherit_extend: /* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_trace_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->trace_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_trace_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;

/* Component parameter lists. DEFINITION parameters are compile-time
   (#define'd), SETTING parameters become fields of the instance struct,
   OUTPUT/PRIVATE are accepted but nowadays replaced by DECLARE variables
   (see cogen_comp_declare). STATE/POLARISATION are obsolete -> error. */
parameters:   def_par set_par out_par state_par pol_par
      {
        $$.def = $1;
        $$.set = $2;
        $$.out = $3;
      }
;


def_par:    /* empty */
      {
        $$ = list_create();
      }
    | "DEFINITION" "PARAMETERS" comp_iformallist
      {
        $$ = $3;
      }
;

set_par:    /* empty */
      {
        $$ = list_create();
      }
    | "SETTING" "PARAMETERS" comp_iformallist
      {
        $$ = $3;
      }
;

out_par:    /* empty */
      {
        $$ = list_create();
      }
    | "OUTPUT" "PARAMETERS" comp_iformallist
      {
        $$ = $3;
      }
    | "PRIVATE" "PARAMETERS" comp_iformallist
      {
        $$ = $3;
      }
;

state_par:    /* empty */
      {
        /* Do nothing */
      }
    | "STATE" "PARAMETERS" comp_iformallist
      {
        /* Issue warning */
        print_error("ERROR: %s is using STATE PARAMETERS\n    %s %s does NOT support this keyword. Please remove line %d.\n", instr_current_filename, MCCODE_NAME,MCCODE_VERSION, instr_current_line);
      }
;

pol_par:    /* empty */
      {
        /* Do nothing */
      }
    | "POLARISATION" "PARAMETERS" comp_iformallist
      {
        /* Issue warning */
        print_error("ERROR: %s is using POLARISATION PARAMETERS\n    %s %s does NOT support this keyword. Please remove line %d.\n", instr_current_filename, MCCODE_NAME,MCCODE_VERSION, instr_current_line);
      }
;


comp_iformallist: '(' comp_iformals ')'
      {
        $$ = $2;
      }
;

comp_iformals:    /* empty */
      {
        $$ = list_create();
      }
    | comp_iformals1
      {
        $$ = $1;
      }
;

comp_iformals1:   comp_iformal
      {
        $$ = list_create();
        list_add($$, $1);
      }
    | comp_iformals1 ',' comp_iformal
      {
        list_add($1, $3);
        $$ = $1;
      }
;

/* One component formal parameter: [type ['*']] name ['=' default].
   No type means double. "vector"/"double *" are pointers that default to
   NULL; "string"/"char *" become fixed char arrays in the generated struct.
   "symbol" is a particle user-variable reference (see USERVARS). */
comp_iformal:  TOK_ID TOK_ID
      {
        struct comp_iformal *formal;
        palloc(formal);
        if(!strcmp($1, "double")) {
          formal->type = instr_type_double;
        } else if(!strcmp($1, "int")) {
          formal->type = instr_type_int;
        } else if(!strcmp($1, "string")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "vector")) {
          formal->type = instr_type_vector;
          formal->isoptional = 1;
          formal->default_value = exp_number("NULL");
        } else if(!strcmp($1, "symbol")) {
          formal->type = instr_type_symbol;
        } else {
          print_error("ERROR: Illegal type %s for component "
          "parameter %s at line %s:%d.\n", $1, $2, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $2;
        $$ = formal;
      }
    | TOK_ID '*' TOK_ID
      {
        struct comp_iformal *formal;
        palloc(formal);
        if(!strcmp($1, "char")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "double")) {
          formal->type = instr_type_vector;
          formal->isoptional = 1;
          formal->default_value = exp_number("NULL");
        } else {
          print_error("ERROR: Illegal type %s* for component "
          "parameter %s at line %s:%d.\n", $1, $3, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $3;
        $$ = formal;
      }
    | TOK_ID
      {
        struct comp_iformal *formal;
        palloc(formal);
        formal->id = str_dup($1);
        formal->isoptional = 0; /* No default value */
        formal->type = instr_type_double;
        $$ = formal;
      }
    | TOK_ID '=' exp
      {
        struct comp_iformal *formal;
        palloc(formal);
        formal->id = $1;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $3;
        formal->type = instr_type_double;
        $$ = formal;
      }
    | TOK_ID TOK_ID '=' exp
      {
        struct comp_iformal *formal;
        palloc(formal);
        if(!strcmp($1, "double")) {
          formal->type = instr_type_double;
        } else if(!strcmp($1, "int")) {
          formal->type = instr_type_int;
        } else if(!strcmp($1, "string")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "vector")) {
          formal->type = instr_type_vector;
        } else if(!strcmp($1, "symbol")) {
          formal->type = instr_type_symbol;
        } else {
          print_error("ERROR: Illegal type %s for component "
          "parameter %s at line %s:%d.\n", $1, $2, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $2;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $4;
        $$ = formal;
      }
    | TOK_ID '*' TOK_ID '=' exp
      {
        struct comp_iformal *formal;
        palloc(formal);
        formal->id = $3;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $5;
        if(!strcmp($1, "char")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "double")) {
          formal->type = instr_type_vector;
        } else {
          print_error("ERROR: Illegal type %s* for component "
          "parameter %s at line %s:%d.\n", $1, $3, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        $$ = formal;
      }
;

/* COMPONENT C code sections ********************************* */
comp_declare:    /* empty */
      {
        $$ = codeblock_new();
      }
    | "DECLARE" codeblock comp_decl_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
    | "DECLARE" comp_decl_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
;

comp_decl_inherit_extend: /* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_decl_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->decl_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_decl_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;

comp_uservars:    /* empty */
      {
        $$ = codeblock_new();
      }
    | "USERVARS" codeblock comp_uservars_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
    | "USERVARS" comp_uservars_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
;

comp_uservars_inherit_extend: /* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_uservars_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->uservar_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_uservars_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;

comp_initialize:   /* empty */
      {
        $$ = codeblock_new();
      }
    | "INITIALISE" codeblock comp_init_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
    | "INITIALISE" comp_init_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
;

comp_init_inherit_extend: /* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_init_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->init_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_init_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;

comp_save:   /* empty */
      {
        $$ = codeblock_new();
      }
    | "SAVE" comp_save_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
    | "SAVE" codeblock comp_save_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
;

comp_save_inherit_extend: /* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_save_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->save_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_save_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;

comp_finally:    /* empty */
      {
        $$ = codeblock_new();
      }
    | "FINALLY" comp_finally_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
    | "FINALLY" codeblock comp_finally_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
;

comp_finally_inherit_extend:/* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_finally_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->finally_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_finally_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;

comp_display:    /* empty */
      {
        $$ = codeblock_new();
      }
    | "DISPLAY" comp_display_inherit_extend
      {
        $$ = codeblock_present($2, NULL);
      }
    | "DISPLAY" codeblock comp_display_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = codeblock_present(cb, $2);
      }
;

comp_display_inherit_extend:/* empty */
      {
        $$ = codeblock_new();
      }
    | "INHERIT" TOK_ID comp_display_inherit_extend
      {
        struct code_block *cb;
        struct comp_def *def;
        cb  = codeblock_new();
        def = read_component($2);
        if (def) {
          struct code_block    *cb1 = def->display_code;
          cb->filename        = cb1->filename;
          cb->quoted_filename = cb1->quoted_filename;
          cb->linenum         = cb1->linenum;
          list_cat(cb->lines,   cb1->lines);
        }
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
    | "EXTEND" codeblock comp_display_inherit_extend
      {
        struct code_block *cb;
        cb  = codeblock_new();
        list_cat(cb->lines, $2->lines);
        list_cat(cb->lines, $3->lines);
        $$ = cb;
      }
;



/* INSTRUMENT grammar ************************************************************* */

/* read instrument definition and catenate if this not the first instance */
/* An instrument may %include another .instr inside its TRACE (see
   `complist: complist instrument'). The included instrument's parameters
   and code blocks are appended to the master instrument_definition, and
   has_included_instr > 0 tells REMOVABLE components to drop out.
   The {...} after instrpar_list is a mid-rule action: it runs before the
   body is parsed, so the instrument name/parameters are known while
   component actual parameters are parsed (see topatexp: TOK_ID). */
//             $1       $2          $3     $4
instrument:   "DEFINE" "INSTRUMENT" TOK_ID instrpar_list
//    $5
      {
        if (!instrument_definition->formals) instrument_definition->formals = $4;
        else { if (list_len($4)) list_cat(instrument_definition->formals,$4); }
        if (!instrument_definition->name)    instrument_definition->name = $3;
        else {
          if (verbose) fprintf(stderr, "Catenate instrument %s to master instrument %s\n", $3, instrument_definition->name);
          instrument_definition->has_included_instr++;
        }
      }
/*
//    $6    $7     $8         $9      $10      $11        $12         $13  $14      $15
      shell search dependency declare uservars initialize instr_trace save finally "END"
      {
        if (!instrument_definition->decls) instrument_definition->decls = $9;
        else list_cat(instrument_definition->decls->lines, $9->lines);
        if (!instrument_definition->vars) instrument_definition->vars = $10;
        else list_cat(instrument_definition->vars->lines, $10->lines);
        if (!instrument_definition->inits) instrument_definition->inits = $11;
        else list_cat(instrument_definition->inits->lines, $11->lines);
        if (!instrument_definition->saves) instrument_definition->saves = $13;
        else list_cat(instrument_definition->saves->lines, $13->lines);
        if (!instrument_definition->finals) instrument_definition->finals = $14;
        else list_cat(instrument_definition->finals->lines, $14->lines);
*/
/* Instrument METADATA goes in the header: after TRACE a METADATA would be
   ambiguous with the trailing METADATA of the last component instance. */
//    $6    $7       $8         $9           $10           $11             $12         $13       $14          $15
      shell metadata dependency comp_declare comp_uservars comp_initialize instr_trace comp_save comp_finally "END"
      {
        /* each instrument's METADATA keeps its own name as source, as in mccode-antlr */
        for (int i=0; i<list_len($7); ++i) {
          struct metadata_struct * m = (struct metadata_struct *) list_access($7, i);
          m->source = $3;
          m->instance = 2;
        }
        if (!instrument_metadata) instrument_metadata = list_create();
        list_cat(instrument_metadata, $7);

        if (!instrument_definition->decls) instrument_definition->decls = $9;
        else list_cat(instrument_definition->decls->lines, $9->lines);
        if (!instrument_definition->vars) instrument_definition->vars = $10;
        else list_cat(instrument_definition->vars->lines, $10->lines);
        if (!instrument_definition->inits) instrument_definition->inits = $11;
        else list_cat(instrument_definition->inits->lines, $11->lines);
        if (!instrument_definition->saves) instrument_definition->saves = $13;
        else list_cat(instrument_definition->saves->lines, $13->lines);
        if (!instrument_definition->finals) instrument_definition->finals = $14;
        else list_cat(instrument_definition->finals->lines, $14->lines);

        instrument_definition->compmap = comp_instances;
        instrument_definition->groupmap = group_instances;
        instrument_definition->complist = comp_instances_list;
        instrument_definition->grouplist = group_instances_list;

        instrument_definition->metadata = list_create();
        if (verbose) fprintf(stderr, "Combine metadata blocks into table\n");
        if (metadata_construct_table(instrument_definition, instrument_metadata)) {
          print_error(MCCODE_NAME ": Combining metadata blocks into table failed for %s\n", instr_current_filename);
          exit(1);
        }
        if (verbose) fprintf(stderr, "Processed %d metadata blocks\n", list_len(instrument_definition->metadata));

        /* Check instrument parameters for uniqueness */
        check_instrument_formals(instrument_definition->formals, instrument_definition->name);
        if (verbose && !error_encountered) fprintf(stderr, "Creating instrument '%s' (with %li component instances)\n", $3, comp_current_index);
      }
;

/* The instrument parameters may be either double (for numeric input),
   int (for integer-only), or char * (for strings). */
instrpar_list:    '(' instr_formals ')'
      {
        $$ = $2;
      }
;

instr_formals:    /* empty */
      {
        $$ = list_create();
      }
    | instr_formals1
      {
        $$ = $1;
      }
;

instr_formals1:   instr_formal
      {
        $$ = list_create();
        list_add($$, $1);
      }
    | instr_formals1 ',' instr_formal
      {
        list_add($1, $3);
        $$ = $1;
      }
;

instr_formal:   TOK_ID TOK_ID
      {
        struct instr_formal *formal;
        palloc(formal);
        if(!strcmp($1, "double")) {
          formal->type = instr_type_double;
        } else if(!strcmp($1, "int")) {
          formal->type = instr_type_int;
        } else if(!strcmp($1, "string")) {
          formal->type = instr_type_string;
        } else {
          print_error("ERROR: Illegal type %s for instrument "
          "parameter %s at line %s:%d.\n", $1, $2, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $2;
        formal->hasunit = 0;
        $$ = formal;
      }
    | TOK_ID '*' TOK_ID
      {
        struct instr_formal *formal;
        palloc(formal);
        if(!strcmp($1, "char")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "double")) {
          formal->type = instr_type_vector;
        } else {
          print_error("ERROR: Illegal type %s* for instrument "
          "parameter %s at line %s:%d.\n", $1, $3, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $3;
        formal->hasunit = 0;
        $$ = formal;
      }
    | TOK_ID  /* Default type is "double" */
      {
        struct instr_formal *formal;
        palloc(formal);
        formal->type = instr_type_double;
        formal->id = $1;
        formal->isoptional = 0; /* No default value */
        formal->hasunit = 0;
        $$ = formal;
      }
    | TOK_ID '=' exp
      {
        struct instr_formal *formal;
        palloc(formal);
        formal->id = $1;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $3;
        formal->type = instr_type_double;
        formal->hasunit = 0;
        $$ = formal;
      }
    | TOK_ID TOK_ID '=' exp
      {
        struct instr_formal *formal;
        palloc(formal);
        if(!strcmp($1, "double")) {
          formal->type = instr_type_double;
        } else if(!strcmp($1, "int")) {
          formal->type = instr_type_int;
        } else if(!strcmp($1, "string")) {
          formal->type = instr_type_string;
        } else {
          print_error("ERROR: Illegal type %s for instrument "
          "parameter %s at line %s:%d.\n", $1, $2, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $2;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $4;
        formal->hasunit = 0;
        $$ = formal;
      }
    | TOK_ID '*' TOK_ID '=' exp
      {
        struct instr_formal *formal;
        palloc(formal);
        formal->id = $3;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $5;
        if(!strcmp($1, "char")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "double")) {
          formal->type = instr_type_vector;
        } else {
          print_error("ERROR: Illegal type %s* for instrument "
          "parameter %s at line %s:%d.\n", $1, $3, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
          formal->hasunit = 0;
        }
        $$ = formal;
      }
    | TOK_ID TOK_ID '/' TOK_STRING
      {
        struct instr_formal *formal;
        palloc(formal);
        if(!strcmp($1, "double")) {
          formal->type = instr_type_double;
        } else if(!strcmp($1, "int")) {
          formal->type = instr_type_int;
        } else if(!strcmp($1, "string")) {
          formal->type = instr_type_string;
        } else {
          print_error("ERROR: Illegal type %s for instrument "
          "parameter %s at line %s:%d.\n", $1, $2, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $2;
        formal->hasunit = 1;
        formal->unit = $4;
        $$ = formal;
      }
    | TOK_ID '*' TOK_ID '/' TOK_STRING
      {
        struct instr_formal *formal;
        palloc(formal);
        if(!strcmp($1, "char")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "double")) {
          formal->type = instr_type_vector;
        } else {
          print_error("ERROR: Illegal type %s* for instrument "
          "parameter %s at line %s:%d.\n", $1, $3, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $3;
        formal->hasunit = 1;
        formal->unit = $5;
        $$ = formal;
      }
    | TOK_ID '/' TOK_STRING
      {
        struct instr_formal *formal;
        palloc(formal);
        formal->type = instr_type_double;
        formal->id = $1;
        formal->isoptional = 0; /* No default value */
        formal->hasunit = 1;
        formal->unit = $3;
        $$ = formal;
      }
    | TOK_ID '/' TOK_STRING '=' exp
      {
        struct instr_formal *formal;
        palloc(formal);
        formal->id = $1;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $5; //$6;
        formal->type = instr_type_double;
        formal->hasunit = 1;
        formal->unit = $3;
        $$ = formal;
      }
    | TOK_ID TOK_ID '/' TOK_STRING  '=' exp
      {
        struct instr_formal *formal;
        palloc(formal);
        if(!strcmp($1, "double")) {
          formal->type = instr_type_double;
        } else if(!strcmp($1, "int")) {
          formal->type = instr_type_int;
        } else if(!strcmp($1, "string")) {
          formal->type = instr_type_string;
        } else {
          print_error("ERROR: Illegal type %s for instrument "
          "parameter %s at line %s:%d.\n", $1, $2, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->id = $2;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $6; // $7;
        formal->hasunit = 1;
        formal->unit = $4;
        $$ = formal;
      }
    | TOK_ID '*' TOK_ID '/' TOK_STRING '=' exp
      {
        struct instr_formal *formal;
        palloc(formal);
        formal->id = $3;
        formal->isoptional = 1; /* Default value available */
        formal->default_value = $7; // $8;
        if(!strcmp($1, "char")) {
          formal->type = instr_type_string;
        } else if(!strcmp($1, "double")) {
          formal->type = instr_type_vector;
        } else {
          print_error("ERROR: Illegal type %s* for instrument "
          "parameter %s at line %s:%d.\n", $1, $3, instr_current_filename, instr_current_line);
          formal->type = instr_type_double;
        }
        formal->hasunit = 1;
        formal->unit = $5;
        $$ = formal;
      }
;

/* INSTRUMENT TRACE grammar ******************************************************* */

/* TRACE is a list of component instances, in beam order. Each accepted
   instance is added both to the comp_instances symbol table (lookup by name,
   for RELATIVE/PREVIOUS(n)) and to comp_instances_list (order, for cogen). */

instr_trace:    "TRACE" complist
;
complist:   /* empty */
      {
        if (!comp_instances)      comp_instances      = symtab_create();
        if (!comp_instances_list) comp_instances_list = list_create();
        if (!group_instances)     group_instances     = symtab_create();
        if (!group_instances_list)group_instances_list= list_create();
      }
    | complist component
      {
        if (!$2->removable) { /* must not be a REMOVABLE COMPONENT after %include instr */
          /* Check that the component instance name has not been used before. */
          if(symtab_lookup(comp_instances, $2->name))
          {
            print_error("ERROR: Multiple use of component instance name "
            "'%s' at line %s:%d.\nPlease change the instance name.\n", $2->name, instr_current_filename, instr_current_line);
            /* Since this is an error condition, we do not
              worry about freeing the memory allocated for
              the component instance. */
          }
          /* check that instance name does not match any OUTPUT/SETTING/DEFINITION parameter */
          else
          {
            if ($2->def) {
              List_handle          liter;
              char                *par;
              struct comp_iformal *formal;

              liter = list_iterate($2->def->out_par);
              while((par = list_next(liter))) {
                if (!strcmp($2->name, par))
                  print_error("ERROR: Component instance name "
              "'%s' matches an internal OUTPUT parameter of component class %s at "
              "line %s:%d.\nPlease change the instance name.\n",
              $2->name, $2->def->name, instr_current_filename, instr_current_line);
              }
              list_iterate_end(liter);

              liter = list_iterate($2->def->set_par);
              while((formal = list_next(liter))) {
                if (!strcmp($2->name, formal->id))
                  print_error("ERROR: Component instance name "
                  "'%s' matches an internal SETTING parameter of component class %s at "
                  "line %s:%d.\nPlease change the instance name.\n",
                  $2->name, $2->def->name, instr_current_filename, instr_current_line);
              }
              list_iterate_end(liter);

              liter = list_iterate($2->def->def_par);
              while((formal = list_next(liter))) {
                if (!strcmp($2->name, formal->id))
                  print_error("ERROR: Component instance name "
                  "'%s' matches an internal DEFINITION parameter of component class %s at "
                  "line %s:%d.\nPlease change the instance name.\n",
                  $2->name, $2->def->name, instr_current_filename, instr_current_line);
              }
              list_iterate_end(liter);
            }

            /* if we come there, instance is not an OUTPUT name */
            symtab_add(comp_instances, $2->name, $2);
            list_add(comp_instances_list, $2);
            if (verbose && $2->def)
              fprintf(stderr, "Component[%li]: %s = %s().\n", comp_current_index, $2->name, $2->def->name);
          }
        } /* if shared */
        else
        {
          if (verbose && $2->def) fprintf(stderr, "Component[%li]: %s = %s() SKIPPED (REMOVABLE COMPONENT when included)\n", comp_current_index, $2->name, $2->def->name);
        }
      }
    | complist instrument
    {
      /* included instrument */
    }
    | complist search
    {
      /* extend the search path inside of trace */
    }
    | complist "SHELL" TOK_STRING TOK_CODE_START code TOK_CODE_END
    {
      /* write the block to file $3, run it, and %include its output $3.instr.
         Unix: the #! line picks the interpreter; Windows: the file extension
         picks the registered program. The rule ends at %} with no lookahead,
         so the include comes before the next token is read. */
      char out[1024], cmd[2200];
      char *line;
      List_handle liter;
      FILE *f = fopen($3, "w");
      if (!f) {
        print_error("SHELL: cannot write %s at line %s:%d.\n", $3, instr_current_filename, instr_current_line);
        exit(-1);
      }
      liter = list_iterate($5->lines);
      while ((line = list_next(liter))) fputs(line, f);
      list_iterate_end(liter);
      fclose(f);
      snprintf(out, sizeof(out), "%s.instr", $3);
#ifdef _WIN32
      /* Run the #! interpreter from PATH, e.g. the conda env's python;
         without #! the file association is used.
         ponytail: python3 -> python only, as Windows Pythons lack python3.exe */
      char interp[256] = "";
      line = list_len($5->lines) ? list_access($5->lines, 0) : "";
      if (!strncmp(line, "#!", 2)) {
        char *s = line + 2 + strspn(line + 2, " \t"), *p;
        int py3;
        for (p = s; *p && !strchr(" \t\r\n", *p); p++)
          if (*p == '/') s = p + 1; /* basename of the #! path */
        if (!strncmp(s, "env", 3) && s[3] && strchr(" \t", s[3]))
          s += 3 + strspn(s + 3, " \t");
        py3 = !strncmp(s, "python3", 7) && s[7] && strchr(" \t\r\n", s[7]);
        snprintf(interp, sizeof(interp), "%s%.*s ", py3 ? "python" : "",
                 (int)strcspn(s + 7 * py3, "\r\n"), s + 7 * py3);
      }
      snprintf(cmd, sizeof(cmd), "%s\"%s\" > \"%s\"", interp, $3, out);
#else
      chmod($3, 0755);
      snprintf(cmd, sizeof(cmd), "%s\"%s\" > \"%s\"", strchr($3, '/') ? "" : "./", $3, out);
#endif
      printf("SHELL: Executing: %s ... ", cmd);
      fflush(stdout);
      if (system(cmd)) {
        printf("SHELL: FAILED %s\n", cmd);
        exit(-1);
      }
      printf("SHELL: success!\n");
      push_include(out);
    }
;

/* Instance name. COPY/MYSELF without a name generate "Comp_<index>";
   COPY(name) generates "name_<index>". */
instname: "COPY" '(' TOK_ID ')'
      {
        char str_index[64];
        sprintf(str_index, "_%li", comp_current_index+1);
        $$ = str_cat($3, str_index, NULL);
      }
    | "MYSELF"
      {
        char str_index[64];
        sprintf(str_index, "_%li", comp_current_index+1);
        $$ = str_cat("Comp", str_index, NULL);
      }
    | "COPY"
      {
        char str_index[64];
        sprintf(str_index, "_%li", comp_current_index+1);
        $$ = str_cat("Comp", str_index, NULL);
      }
    | TOK_ID
      {
        $$ = $1;
      }
;

/* Right-hand side of "COMPONENT name = ...": a component class with actual
   parameters, or a COPY of an earlier instance (optionally overriding some
   parameters; symtab_cat keeps the first entry, so $5 wins over the source).
   read_component() may recursively parse the .comp file here, and returns
   NULL (after printing an error) if it cannot. */
instref: "COPY" '(' compref ')' actuallist /* make a copy of a previous instance, with def+set */
      {
        struct comp_inst *comp_src;
        struct comp_inst *comp;
        comp_src = $3;
        if (!comp_src) {
          print_error("ERROR: COPY of an undefined component instance at line %s:%d.\n",
            instr_current_filename, instr_current_line);
          YYABORT;
        }
        palloc(comp);
        comp->def    = comp_src->def;
        /* now catenate src and actual parameters */
        comp->actuals= symtab_create();
        symtab_cat(comp->actuals, $5);
        symtab_cat(comp->actuals, comp_src->actuals);
        /* All other properties are initialized from fresh */
        comp->extend = codeblock_new();
        comp->group  = NULL;
        comp->jump   = list_create();
        comp->when   = NULL;
        comp->metadata = list_create();
        $$ = comp;
      }
    | "COPY" '(' compref ')'
      {
        struct comp_inst *comp_src;
        struct comp_inst *comp;
        comp_src = $3;
        if (!comp_src) {
          print_error("ERROR: COPY of an undefined component instance at line %s:%d.\n",
            instr_current_filename, instr_current_line);
          YYABORT;
        }
        palloc(comp);
        comp->defpar = comp_src->defpar;
        comp->setpar = comp_src->setpar;
        comp->def    = comp_src->def;
        comp->actuals= comp_src->actuals;
        /* All other properties are initialized from fresh */
        comp->extend = codeblock_new();
        comp->group  = NULL;
        comp->jump   = list_create();
        comp->when   = NULL;
        comp->metadata = list_create();
        $$ = comp;
      }
    | TOK_ID actuallist /* define new instance with def+set parameters */
      {
        struct comp_def *def;
        struct comp_inst *comp;
        def = read_component($1);

        palloc(comp);
        comp->def          = def;
        comp->extend = codeblock_new();
        comp->group  = NULL;
        comp->jump   = list_create();
        comp->when   = NULL;
        comp->actuals= $2;
        comp->metadata = list_create();
        $$ = comp;
      }
;

removable:    /* empty */
      {
        $$ = 0;
      }
    | "REMOVABLE"
      {
        $$ = instrument_definition->has_included_instr; /* ignore comp if included from other instrument */
      }
;


cpuonly:    /* empty */
      {
        $$ = 0;
      }
    | "CPU"
      {
        $$ = 1;
	if (strstr(instrument_definition->dependency," -DFUNNEL ") == NULL)
	  dependency_add(" -DFUNNEL ");
      }
;

/* A full component instance:
     [REMOVABLE] [CPU] [SPLIT [n]] COMPONENT name = class(params)
     [WHEN cond] AT (...) ref [ROTATED (...) ref] [GROUP g] [EXTEND %{..%}]
     [JUMP ...]* [METADATA ...]*
   Split in two actions: the mid-rule action (after instref) names and
   numbers the instance and checks its parameters, so that MYSELF in
   WHEN/AT/ROTATED/JUMP expressions resolves. MYSELF inside the actual
   parameters (instref) is parsed before that and is an error (myself_comp is
   reset to NULL after each instance). The final action stores the placement and
   GROUP/EXTEND/JUMP/METADATA. Positional values: $8 is the mid-rule action
   itself, so $9 = when ... $15 = metadata. */
component: removable cpuonly split "COMPONENT" instname '=' instref
      {
        struct comp_inst *comp;
        myself_comp = comp = $7;

        if (comp->metadata == NULL || list_undef(comp->metadata)) comp->metadata = list_create();

        comp->name  = $5;
        comp->split = $3;
        comp->cpuonly = $2;
        if (!comp->cpuonly && comp->def) { /* def is NULL if class not found */
          comp->cpuonly = comp->def->flag_noacc;
        }
        comp->removable = $1;
        ++comp_current_index;  /* Count all declarations for COPY names. */
        comp->index = list_len(comp_instances_list) + 1;  /* Final TRACE index, excluding dropped REMOVABLEs. */
        
        if(comp->def != NULL)
        {
          /* Check actual parameters against definition and
                         setting parameters. */
          comp_formals_actuals(comp, comp->actuals);
        }
      }
      when place orientation groupref extend jumps metadata
      {
        struct comp_inst *comp = myself_comp;

        if ($9) comp->when  = $9;

        palloc(comp->pos);
        comp->pos->place           = $10.place;
        comp->pos->place_rel       = $10.place_rel;
        comp->pos->orientation     = $11.orientation;
        /* no ROTATED: orientation is taken relative to the AT reference */
        comp->pos->orientation_rel =
            $11.isdefault ? $10.place_rel : $11.orientation_rel;

        if ($12 && !comp->removable) {
          comp->group = $12;    /* component is part of an exclusive group */
          /* store first and last comp of group. Check if a SPLIT is inside */
          if (!comp->group->first_comp) {
             comp->group->first_comp       = comp->name;
             comp->group->first_comp_index = comp->index;
          }
          comp->group->last_comp      =comp->name;
          comp->group->last_comp_index=comp->index;
          if (comp->split) {
	    if (strcmp(comp->name, comp->group->first_comp)) {
	      print_error("FATAL ERROR:\n\tComponent %s=%s() at line %s:%d is in GROUP %s and has a SPLIT.\n"
			  "\tOnly the first component of a GROUP may impose SPLIT, so please only include \n"
			  "\tSPLIT on %s (first in GROUP) or better yet to an earlier component!\n\n",
			  comp->name, comp->def->name, instr_current_filename, instr_current_line, $12->name,
			  comp->group->first_comp);
	      exit(-1);
	    } else {
	      print_warn(NULL," Component %s=%s() at line %s:%d is 1st in GROUP %s and has a SPLIT.\n"
			  "\tBest practice is to move the SPLIT to an earlier component.\n\n",
			  comp->name, comp->def->name, instr_current_filename, instr_current_line, $12->name);
	    }
	  }
        }
        if ($13->linenum) {
	  comp->extend= $13;  /* EXTEND block*/
	}
        if (list_len($14))  comp->jump  = $14;

        /* one or more metadata statements -- the Component definition *can also* add to this list */
        /* So the list *was* created above and should not be re-created now! */
        if (list_len($15)){
         metadata_assign_from_instance($15);
         list_cat(comp->metadata, $15);
        }

        debugn((DEBUG_HIGH, "Component[%i]: %s = %s().\n", comp_current_index, $5, $7->def->name));
        /* this comp will be 'previous' for the next, except if removed at include */
        if (!comp->removable) previous_comp = comp;
        myself_comp = NULL; /* MYSELF is only valid inside an instance */
        $$ = comp;

      }
;

split:    /* empty */
      {
        $$ = NULL;
      }
    | "SPLIT"
      {
        $$ = exp_number("10");
      }
    | "SPLIT" exp
      {
        $$ = $2;
      }
;


actuallist:   '(' actuals ')'
      {
        $$ = $2;
      }
;

actuals:    /* empty */
      {
        $$ = symtab_create();
      }
    | actuals1
      {
        $$ = $1;
      }
;

actuals1:   TOK_ID '=' exp
      {
        $$ = symtab_create();
        symtab_add($$, $1, $3);
        str_free($1);
      }
    | actuals1 ',' TOK_ID '=' exp
      {
        symtab_add($1, $3, $5);
        str_free($3);
        $$ = $1;
      }
;

when: /* empty */
    {
      $$ = NULL;
    }
  | "WHEN" exp
    {
      $$ = $2;
    }
;

place:      "AT" coords reference
      {
        $$.place = $2;
        $$.place_rel = $3;
      }
;

orientation:    /* empty */
      {
        $$.orientation = coords_exp_origo(); /* Default to (0,0,0). */
        $$.isdefault = 1; /* No ROTATED modifier was present */
      }
    | "ROTATED" coords reference
      {
        $$.orientation = $2;
        $$.orientation_rel = $3;
        $$.isdefault = 0;
      }
;


reference:    "ABSOLUTE"
      {
        $$ = NULL;
      }
    | "RELATIVE" "ABSOLUTE"
      {
        $$ = NULL; /* tolerate this reference error */
      }
    | "RELATIVE" compref
      {
        $$ = $2;
      }
;

/* component is part of an exclusive group */
groupref:  /* empty */
      {
        $$ = NULL;
      }
    | "GROUP" groupdef
      {
        $$ = $2;
      }
;

groupdef:   TOK_ID
      {
        struct group_inst *group;
        struct Symtab_entry *ent;

        ent = symtab_lookup(group_instances, $1);
        if(ent == NULL)
        {
          palloc(group);    /* create new group instance */
          group->name       = $1;
          group->index      = 0;
          group->first_comp = NULL;
          group->last_comp  = NULL;
          group->first_comp_index = 0;
          group->last_comp_index  = 0;
          symtab_add(group_instances, $1, group);
          list_add(group_instances_list, group);
        }
        else
          group = ent->val;
        $$ = group;
      }
;

compref: "PREVIOUS"
      {
        if (previous_comp) {
          $$ = previous_comp;
        } else {
          print_warn(NULL, "Found invalid PREVIOUS reference at line %s:%d. Using ABSOLUTE.\n", instr_current_filename, instr_current_line);
          $$ = NULL;
        }
      }
    | "PREVIOUS" '(' TOK_NUMBER ')'
      {
        /* get the $3 previous item in comp_instances */
        struct Symtab_entry *entry;
        int index;
        index = atoi($3);
        entry = symtab_previous(comp_instances, index);
        if (!index || !entry) { /* invalid index reference */
          print_warn(NULL, "Found invalid PREVIOUS(%i) reference at line %s:%d. Using ABSOLUTE.\n", index, instr_current_filename, instr_current_line);
          $$ = NULL;
        } else {
          $$ = entry->val;
        }
      }
    | TOK_ID
      {
        struct comp_inst *comp;
        struct Symtab_entry *ent;

        ent = symtab_lookup(comp_instances, $1);
        comp = NULL;
        if(ent == NULL)
          print_error("ERROR: Reference to undefined component instance %s at line %s:%d.\n",
          $1, instr_current_filename, instr_current_line);
        else
          comp = ent->val;
        str_free($1);
        $$ = comp;
      }
;

coords:     '(' exp ',' exp ',' exp ')'
      {
        $$.x = $2;
        $$.y = $4;
        $$.z = $6;
      }
;

/* EXTEND block executed after component instance */
extend:   /* empty */
      {
        $$ = codeblock_new();
      }
    | "EXTEND" codeblock
      {
        $$ = $2;
      }
;

metadata:
{
  $$ = list_create();
}
| metadata1
{
  $$ = $1;
}
;

metadata1: metadatum
{
  $$ = list_create();
  list_add($$, $1);
}
| metadata1 metadatum
{
  list_add($1, $2);
  $$ = $1;
}
;


/* type and name are identifiers or quoted strings, stored without the quotes.
   As in mccode-antlr, a name with spaces keeps them (escaped for the generated C),
   so it stays one entry in the space-separated --meta-defined output. */
metaword: TOK_ID | TOK_STRING
;

metadatum:
"METADATA" metaword metaword codeblock
{
  struct metadata_struct * metadatum;
  palloc(metadatum);
  metadatum->source = NULL;
  metadatum->type = $2;
  if (strchr($3, ' ')) {
    char * quoted = malloc(strlen($3) + 3);
    sprintf(quoted, "\"%s\"", $3);
    metadatum->name = str_quote(quoted);
    free(quoted);
  } else metadatum->name = $3;
  metadatum->lines = list_create();
  if (list_len($4->lines)) { /* without the leading #line directive */
    List_handle liter = list_iterate($4->lines);
    char *line = list_next(liter);
    while ((line = list_next(liter))) list_add(metadatum->lines, line);
    list_iterate_end(liter);
  }
  $$ = metadatum; // This would be very bad to omit. Don't do that!
}
;


jumps: /* empty */
    {
      $$ = list_create();
    }
  | jumps1
    {
      $$ = $1;
    }
;

jumps1: jump
    {
      $$ = list_create();
      list_add($$, $1);
    }
  | jumps1 jump
    {
      list_add($1, $2);
      $$ = $1;
    }
;

jump: "JUMP" jumpname jumpcondition
    {
      struct jump_struct *jump;
      palloc(jump);
      jump->target      =$2.name;
      jump->target_index=$2.index;
      jump->condition  = $3.condition;
      jump->iterate    = $3.iterate;
      $$=jump;
    }
;

jumpcondition: "WHEN" exp
    {
      $$.condition = $2;
      $$.iterate   = 0;
    }
  | "ITERATE" exp
    {
      $$.condition = $2;
      $$.iterate   = 1;
    }
;

/* JUMP target. index is relative (PREVIOUS=-1, NEXT=+1, MYSELF=0) or 0 for
   a named target. cogen.c (detect_skipable_transforms) makes it absolute and
   reports unknown names; it can not be checked here, the target may come later. */
jumpname: "PREVIOUS"
    {
      $$.name  = str_dup("PREVIOUS");
      $$.index = -1;
    }
  | "PREVIOUS" '(' TOK_NUMBER ')'
    {
      $$.name  = str_cat("PREVIOUS_", $3, NULL);
      $$.index = -atoi($3);
    }
  | "MYSELF"
    {
      $$.name  = str_dup("MYSELF");
      $$.index = 0;
    }
  | "NEXT"
    {
      $$.name  = str_dup("NEXT");;
      $$.index = +1;
    }
  | "NEXT" '(' TOK_NUMBER ')'
    {
      $$.name  = str_cat("NEXT_", $3, NULL);
      $$.index = +atoi($3);    }
  | TOK_ID
    {
      $$.name  = str_dup($1);
      $$.index = 0;
    }
;


/* SHELL "cmd": run cmd at parse time (code generation aborts if it fails). */
shell:
    {
    }
  | "SHELL" TOK_STRING
    {
      printf("SHELL: Executing: %s ... ",$2);
      int ret_val = system($2);
      if (ret_val != 0) {
	printf("SHELL: FAILED %s\n", $2);
	exit(-1);
      } else {
	printf("SHELL: success!\n");
      }
    }

/* SEARCH "dir" / SEARCH SHELL "cmd": add component search directories,
   either literally or one per output line of cmd. */
search: "SEARCH" TOK_STRING
    {
      add_search_dir($2);
      record_search($2, 0);
    }
  | "SEARCH" "SHELL" TOK_STRING
    {
      record_search($3, 1);
      FILE *sfp;
      char svalue[1025];
      sfp = popen($3, "r");
      if (sfp == NULL) {
        printf("SEARCH: FAILED to run search path command %s\n", $3);
        exit(-1);
      }
      while (fgets(svalue, sizeof(svalue), sfp) != NULL){
        // Make a copy of the char array -- We can't free this memory until the program is done, so we're going to leak it :/
        char * path = calloc(strlen(svalue)+2, sizeof(char)); // +1 for a PATHSEP
        strcpy(path, svalue);
        // Remove the trailing newline (and/or carriage return) which is almost-certainly present
        path[strcspn(path, "\r\n")] = 0;
        size_t len = strlen(path);
        if (!len) { free(path); continue; } // skip empty lines
        // Ensure the path specification *ends* in a PATHSEP character
        if (path[len-1] != MC_PATHSEP_C) strcat(path, MC_PATHSEP_S);
        // Add the specified path to the search list
        add_search_dir(path);
      }
      pclose(sfp);
    }
;

/* DEPENDENCY "flags": extra compiler flags, collected (de-duplicated) in
   instrument_definition->dependency and printed as "CFLAGS=..." at the end
   of the run, plus in the generated file header, for mcrun to pick up. */
dependency:
    {
    }
  | "DEPENDENCY" TOK_STRING
    {
      if (strstr(instrument_definition->dependency,$2) == NULL) {
	dependency_add(" ");
	dependency_add($2);
      }
    }
;

noacc:
    {
      /* Comp class should work on GPU */
      $$ = 0;
    }
  | "NOACC" 
    {
      /* Comp class is CPU only */
      $$ = 1;
      if (strstr(instrument_definition->dependency," -DFUNNEL ") == NULL)
	dependency_add(" -DFUNNEL ");
    }
;

/* C expressions used to give component actual parameters **********************
   Top-level comma (',') operator NOT allowed.
   The parser does not understand C: an expression is just a sequence of
   tokens with balanced (), [] and {}, glued back into a string (CExp).
   The comma restriction is what lets "a=1, b=2" split into separate
   actual parameters, while "f(x, y)" stays one expression (genexp allows
   commas inside brackets). The empty mid-rule action records the start
   line of the expression. */
exp:      { $<linenum>$ = instr_current_line; } topexp
      {
        CExp e = $2;
        exp_setlineno(e, $<linenum>1 );
        $$ = e;
      }
;

topexp:     topatexp
      {
        $$ = $1;
      }
    | topexp topatexp
      {
        $$ = exp_compound(2, $1, $2);
        exp_free($2);
        exp_free($1);
      }
;

/* An atomic top-level C expression: either a parenthesized expression, or a
   single token that is NOT comma (','). */
topatexp:   "PREVIOUS"
      {
        if (previous_comp) {
          $$ = exp_ctoken(previous_comp->name);
        } else {
          $$ = exp_number("0");
          print_error("ERROR: Found invalid PREVIOUS reference at line %s:%d. Please fix (add a component instance before).\n", instr_current_filename, instr_current_line);
        }
      }
    | "MYSELF"
      {
        if (myself_comp) {
          $$ = exp_ctoken(myself_comp->name);
        } else {
          $$ = exp_number("0");
          print_error("ERROR: MYSELF can not be used here at line %s:%d. It is only available "
            "after the component parameters (WHEN, AT, ROTATED, JUMP, ...).\n",
            instr_current_filename, instr_current_line);
        }
      }

    | TOK_ID
      {
        /* Identifiers are tagged as instrument parameter (exp_id) or anything
           else (exp_extern_id), so cogen can tell the two apart. */
        List_handle liter=NULL;
        struct instr_formal *formal;
        /* Check if this is an instrument parameter or not. */
        /* ToDo: This will be inefficient if the number of
                       instrument parameters is really huge. */
        /* check if instrument parameters have been defined */
        if (instrument_definition->formals)
          liter = list_iterate(instrument_definition->formals);
        if (liter)
	          while((formal = list_next(liter)))
        {
          if($1 && formal->id && strcmp($1, "NULL") && !strcmp($1, formal->id))
          {
            /* It was an instrument parameter */
            $$ = exp_id($1); /* convert to instrument parameter */
            goto found;
          }
        }
        if (liter) list_iterate_end(liter);
        /* It was an external id. */
        $$ = exp_extern_id($1);
      found:
        str_free($1);
      }
    | TOK_NUMBER
      {
        $$ = exp_number($1);
        str_free($1);
      }
    | TOK_STRING
      {
        $$ = exp_string($1);
        str_free($1);
      }
    | TOK_CTOK
      {
        $$ = exp_ctoken($1);
        str_free($1);
      }
    | '='
      {
        $$ = exp_ctoken("=");
      }
    | '*'
      {
        $$ = exp_ctoken("*");
      }
    | '/'
      {
        $$ = exp_ctoken("/");
      }
    | '(' genexp ')'
      {
        CExp p1 = exp_ctoken("(");
        CExp p2 = exp_ctoken(")");
        $$ = exp_compound(3, p1, $2, p2);
        exp_free(p2);
        exp_free(p1);
        exp_free($2);
      }
    | '(' ')'
      {
        CExp p1 = exp_ctoken("(");
        CExp p2 = exp_ctoken(")");
        $$ = exp_compound(2, p1, p2);
        exp_free(p2);
        exp_free(p1);
      }
    | '[' genexp ']'
      {
        CExp p1 = exp_ctoken("[");
        CExp p2 = exp_ctoken("]");
        $$ = exp_compound(3, p1, $2, p2);
        exp_free(p2);
        exp_free(p1);
        exp_free($2);
      }
    | '[' ']'
      {
        CExp p1 = exp_ctoken("[");
        CExp p2 = exp_ctoken("]");
        $$ = exp_compound(2, p1, p2);
        exp_free(p2);
        exp_free(p1);
      }
    | '{' genexp '}'
      {
        CExp p1 = exp_ctoken("{");
        CExp p2 = exp_ctoken("}");
        $$ = exp_compound(3, p1, $2, p2);
        exp_free(p2);
        exp_free(p1);
        exp_free($2);
      }
    | '{' '}'
      {
        CExp p1 = exp_ctoken("{");
        CExp p2 = exp_ctoken("}");
        $$ = exp_compound(2, p1, p2);
        exp_free(p2);
        exp_free(p1);
      }
;

/* Any C expression, including a top-level comma (',') operator. */
genexp:     genatexp
      {
        $$ = $1;
      }
    | genexp genatexp
      {
        $$ = exp_compound(2, $1, $2);
        exp_free($2);
        exp_free($1);
      }
;

genatexp:   topatexp
      {
        $$ = $1;
      }
    | ','
      {
        $$ = exp_ctoken(",");
      }
;


/* C code blocks ************************************************************ */
/* %{ ... %}: the lexer sends each line verbatim (TOK_CODE_LINE); they are
   collected unchanged, with the file name and %{ line for diagnostics.
   A non-empty block starts with a #line directive, so its origin survives
   INHERIT/EXTEND concatenation. */
codeblock:    TOK_CODE_START code TOK_CODE_END
      {
        $$ = codeblock_new();
        $$->filename = instr_current_filename;
        $$->quoted_filename = str_quote(instr_current_filename);
        $$->linenum = $1;
        if (list_len($2->lines) > 0) {
          list_add($$->lines, line_directive($1 + 1, instr_current_filename));
          list_cat($$->lines, $2->lines);
        }
      }
;

code:     /* empty */
      {
        $$ = codeblock_new();
      }

    | code TOK_CODE_LINE
      {
        list_add($1->lines, $2);
        $$ = $1;
      }
;

%%

/* end of grammar *********************************************************** */


/* Name of the file currently being parsed. */
char *instr_current_filename = NULL;
/* Number of the line currently being parsed. */
int instr_current_line = 0;
/* current instance index */
long comp_current_index=0;

/* Result from parsing instrument definition. */
struct instr_def *instrument_definition;

/* Map from names to component instances. */
Symtab comp_instances;

/* Will store component instance for PREVIOUS and MYSELF reference */
struct comp_inst *previous_comp=NULL;
struct comp_inst *myself_comp=NULL;

/* Map from names to component group instances. */
Symtab group_instances;

/* Map from names to embedded libraries */
Symtab lib_instances;

/* List of components, in the order they where declared in the instrument
   definition. */
List comp_instances_list;

/* List of component groups, in the order they where declared in the instrument
   definition. */
List group_instances_list;

List metadata_list;

/* Filename for outputting generated simulation program ('-' means stdin). */
static char *output_filename;

/* Verbose parsing/code generation */
char verbose = 0;

/* Are we generating code for the "lint" mode? (only for Python mode) */
char lint = 0;

/* Python mode: name of generated McStasScript instrument (NULL means
   default, i.e. the instrument name with a "_generated" suffix) */
char *pygen_instrument_name = NULL;

/* Python mode: do not translate %Example lines into McStasScript tests */
char pygen_no_tests = 0;

/* include instrument source code in executable ? */
char embed_instrument_file = 0;

/* Map of already-read components. */
Symtab read_components = NULL;

/* name of executable, e.g. mcstas or mcxtrace */
char *executable_name=NULL;

/* A "#line n \"file\"" directive, as a code line. */
char *
line_directive(int line, char *filename)
{
  char *quoted = str_quote(filename);
  char *s = mem(strlen(quoted) + 32);
  sprintf(s, "#line %d \"%s\"\n", line, quoted);
  str_free(quoted);
  return s;
}

/* Mark a component code section as written (present), even when empty.
   Its line number comes from the section's own %{ block when there is one,
   else from the current line. Absent sections keep linenum -1. */
static struct code_block *
codeblock_present(struct code_block *cb, struct code_block *own)
{
  if (own) {
    cb->linenum         = own->linenum;
    cb->filename        = own->filename;
    cb->quoted_filename = own->quoted_filename;
  }
  if (cb->linenum <= 0)
    cb->linenum = instr_current_line > 0 ? instr_current_line : 1;
  return cb;
}

/* Append s to the instrument CFLAGS without overflowing the fixed buffer. */
static void
dependency_add(char *s)
{
  char  *d = instrument_definition->dependency;
  size_t n = strlen(d);
  snprintf(d + n, sizeof(instrument_definition->dependency) - n, "%s", s);
}

/* Print a summary of the command usage. */
static void
print_usage(void)
{
  fprintf(stderr, MCCODE_NAME " " GENERATE_LANG " generator version " MCCODE_VERSION " (" MCCODE_DATE ")\n");
  fprintf(stderr, "Compiler of the " MCCODE_NAME " ray-trace simulation package\n");
  fprintf(stderr, "Usage:\n");
#if defined(GENERATE_C)
  fprintf(stderr, "  %s [-o file] [-I dir1 ...] [-t] [-p] [-v] "
    "[--no-main] [--no-runtime] [--verbose] file\n", executable_name);
#elif defined(GENERATE_PY)
  fprintf(stderr, "  %s [-o file] [-v] [--verbose] [--lint] "
    "[--instrument-name=NAME] [--no-tests] file\n", executable_name);
#endif
  fprintf(stderr, "      -o FILE --output-file=FILE Place " GENERATE_LANG " output in file FILE.\n");
  fprintf(stderr, "      -v      --version          Prints " MCCODE_NAME " full version header.\n");
  fprintf(stderr, "              --version-num      Prints " MCCODE_NAME " version number only.\n");
  fprintf(stderr, "      --verbose                  Display compilation process steps.\n");
#if defined(GENERATE_C)
  fprintf(stderr, "      -I DIR  --search-dir=DIR   Append DIR to the component search list. \n");
  fprintf(stderr, "      -t      --trace            Enable 'trace' mode for instrument display. (Enabled by default)\n");
  fprintf(stderr, "              --no-trace         Disable 'trace' mode for instrument display.\n");
  fprintf(stderr, "      --no-main                  Do not create main(), for external embedding.\n");
  fprintf(stderr, "      --no-runtime               Do not embed run-time libraries.\n");
  fprintf(stderr, "      --source                   Embed the instrument source code in executable.\n");
#elif defined(GENERATE_PY)
  fprintf(stderr, "      --lint                     Generate a .py script for McStasScript\n");
  fprintf(stderr, "                                 style \"diagnostic\" linting.\n");
  fprintf(stderr, "      --instrument-name=NAME     Name of the McStasScript instrument\n");
  fprintf(stderr, "                                 (default: instrument name + \"_generated\").\n");
  fprintf(stderr, "      --no-tests                 Do not translate %%Test/%%Example lines into\n");
  fprintf(stderr, "                                 McStasScript tests (instr.add_test).\n\n");
#endif
  fprintf(stderr, "  The instrument description file will be processed and translated into " GENERATE_LANG ".\n");
#if defined(GENERATE_C)
  fprintf(stderr, "  If run-time libraries are not embedded, you will have to pre-compile\n");
  fprintf(stderr, "    them (.c -> .o) before assembling the program.\n");
  /* fixme: should use get_sys_dir here? And update the text? */
#endif
  fprintf(stderr, "  The default component search list is usually defined by the environment\n");
  fprintf(stderr, "    variable '" MCCODE_LIBENV "' %s (default is "
  #if MCCODE_PROJECT == 1
    MCSTAS
  #elif MCCODE_PROJECT == 2
    MCXTRACE
  #endif
  ") \n", getenv(MCCODE_LIBENV) ? getenv(MCCODE_LIBENV) : "");
  fprintf(stderr, "  Use 'run' to both run " MCCODE_NAME " and the C compiler.\n");
  fprintf(stderr, "  Use 'gui' to run the " MCCODE_NAME " GUI.\n");
  fprintf(stderr, "DOC:      Please visit <" MCCODE_BUGREPORT ">\n");
}

/* Print a summary of the command usage and exit with error. */
static void
print_usage_error(void)
{
  print_usage();
  exit(1);
}

/* Print McCode version and copyright. */
static void
print_version(char shrt)
{
  if (shrt)
    printf(MCCODE_VERSION "\n");
  else
    printf(MCCODE_NAME " code generator version " MCCODE_VERSION " (" MCCODE_DATE ")\n"
    "Copyright (C) DTU Physics and Risoe National Laboratory, 1997-" MCCODE_YEAR "\n"
    "Additions (C) Institut Laue Langevin, 2003-2019\n"
    "All rights reserved\n\nComponents are (C) their authors, see component headers.\n");
  exit(0);
}

/* Construct default filename for simulation output from instrument file
   name. Strip any leading directory path and trailing .instr, and add .c to
   the end. */
static char *
make_output_filename(char *name)
{
  char *p;
  int l;

  /* Find basename */
  p = strrchr(name, '/');
  if(p == NULL)
    p = name;     /* No initial path. */
  else
    p++;      /* Point past last '/' character. */

  /* Check for trailing .instr suffix. */
  l = strlen(p);
  if(l > 6 && !strcmp(&p[l - 6], ".instr"))
  {
    char *tmp = str_dup(p);
    tmp[l - 6] = '\0';
    p = str_cat(tmp, GENERATE_EXT, NULL);
    str_free(tmp);
  }
  else
    p = str_cat(p, GENERATE_EXT, NULL);
  return p;
}


static void
set_output_filename(char *name)
{
  output_filename = str_dup(name);
}

/* Parse command line options. */
static void
parse_command_line(int argc, char *argv[])
{
  int i;

  output_filename                        = NULL;
  verbose                                = 0;
  lint                                   = 0;
  instr_current_filename                 = NULL;
  instrument_definition->use_default_main= 1;
  instrument_definition->include_runtime = 1;
  instrument_definition->enable_trace    = 1;
  instrument_definition->portable        = 0;
  executable_name                        = argv[0];
  for(i = 1; i < argc; i++)
  {
    if(!strcmp("-o", argv[i]) && (i + 1) < argc)
      set_output_filename(argv[++i]);
    else if(!strncmp("-o", argv[i], 2))
      set_output_filename(&argv[i][2]);
    else if(!strcmp("--output-file", argv[i]) && (i + 1) < argc)
      set_output_filename(argv[++i]);
    else if(!strncmp("--output-file=", argv[i], 14))
      set_output_filename(&argv[i][14]);
#if defined(GENERATE_C)
    else if(!strcmp("-I", argv[i]) && (i + 1) < argc)
      add_search_dir(argv[++i]);
    else if(!strncmp("-I", argv[i], 2))
      add_search_dir(&argv[i][2]);
    else if(!strcmp("--search-dir", argv[i]) && (i + 1) < argc)
      add_search_dir(argv[++i]);
    else if(!strncmp("--search-dir=", argv[i], 13))
      add_search_dir(&argv[i][13]);
    else if(!strcmp("-t", argv[i]))
      instrument_definition->enable_trace = 1;
    else if(!strcmp("--trace", argv[i]))
      instrument_definition->enable_trace = 1;
    else if(!strcmp("--no-trace", argv[i]))
      instrument_definition->enable_trace = 0;
    else if(!strcmp("-p", argv[i]))
      instrument_definition->portable = 1;
    else if(!strcmp("--portable", argv[i]))
      instrument_definition->portable = 1;
    else if(!strcmp("--source", argv[i]))
      embed_instrument_file = 1;
    else if(!strcmp("--no-main", argv[i]))
      instrument_definition->use_default_main = 0;
    else if(!strcmp("--no-runtime", argv[i]))
      instrument_definition->include_runtime = 0;
#elif defined(GENERATE_PY)
    else if(!strcmp("--lint", argv[i]))
      lint = 1;
    else if(!strcmp("--instrument-name", argv[i]) && (i + 1) < argc)
      pygen_instrument_name = str_dup(argv[++i]);
    else if(!strncmp("--instrument-name=", argv[i], 18))
      pygen_instrument_name = str_dup(&argv[i][18]);
    else if(!strcmp("--no-tests", argv[i]))
      pygen_no_tests = 1;
#endif
    else if(!strcmp("-v", argv[i]))
      print_version(0);
    else if(!strcmp("--version", argv[i]))
      print_version(0);
    else if(!strcmp("--version-num", argv[i]))
      print_version(1);
    else if(!strcmp("-h", argv[i]))
      { print_usage(); exit(0); }
    else if(!strcmp("--help", argv[i]))
      { print_usage(); exit(0); }
    else if(!strcmp("--verbose", argv[i]))
      verbose = 1;
    else if(argv[i][0] != '-')
    {
      if(instr_current_filename != NULL)
        print_usage_error();    /* Multiple instruments given. */
      instr_current_filename = str_dup(argv[i]);
    }
    else
      print_usage_error();
  }

  /* Instrument filename must be given. */
  if(instr_current_filename == NULL)
    print_usage_error();
  /* If no '-o' option was given for INSTR.instr, default to INSTR.c  */
  if(output_filename == NULL)
    output_filename = make_output_filename(instr_current_filename);
}


int
main(int argc, char *argv[])
{
  FILE *file;
  int err;

#ifdef MAC
  argc = ccommand(&argv);
#endif

  yydebug = 0;      /* If 1, then bison gives verbose parser debug info. */

  palloc(instrument_definition); /* Allocate instrument def. structure. */
  /* init root instrument to NULL */
  instrument_definition->formals   = NULL;
  instrument_definition->name      = NULL;
  instrument_definition->decls     = NULL;
  instrument_definition->inits     = NULL;
  instrument_definition->saves     = NULL;
  instrument_definition->finals    = NULL;
  instrument_definition->compmap   = NULL;
  instrument_definition->groupmap  = NULL;
  instrument_definition->complist  = NULL;
  instrument_definition->grouplist = NULL;
  instrument_definition->metadata  = NULL;
  instrument_definition->has_included_instr=0;
  comp_instances      = NULL;
  comp_instances_list = NULL;
  group_instances     = NULL;
  group_instances_list= NULL;
  parse_command_line(argc, argv);
  if(!strcmp(instr_current_filename, "-"))
  {
    instrument_definition->source = str_dup("<stdin>");
    file = fdopen(0, "r");  /* Lone '-' designates stdin. */
  }
  else
  {
    instrument_definition->source = str_dup(instr_current_filename);
    file = fopen(instr_current_filename, "r");
  }
  if(file == NULL)
    fatal_error(MCCODE_NAME ": Instrument definition file `%s' not found\n",
    instr_current_filename);
  instrument_definition->quoted_source =
    str_quote(instrument_definition->source);
  if (verbose) {
    fprintf(stderr, MCCODE_NAME " version " MCCODE_VERSION "\n");
    fprintf(stderr, "Analyzing file            %s\n", instrument_definition->quoted_source);
  }
  instr_current_line = 1;
  lex_new_file(file);
  read_components = symtab_create(); /* Create table of components. */
  lib_instances   = symtab_create(); /* Create table of libraries. */
  err = yyparse();
  fclose(file);
  if (err != 0 && !error_encountered) error_encountered++;
  if(error_encountered != 0)
  {
    print_error(MCCODE_NAME ": %i Errors encountered during parse of %s.\n",
      error_encountered, instr_current_filename);
#ifdef GENERATE_C
    if (verbose) {
      fprintf(stderr, "Please check the usual grammar:\n");
      fprintf(stderr, "DEFINE INSTRUMENT\n");
      fprintf(stderr, "DECLARE\n");
      fprintf(stderr, "INITIALIZE\n");
      fprintf(stderr, "TRACE\n");
      fprintf(stderr, "  {SPLIT} COMPONENT name = comp(parameters) {WHEN condition}\n");
      fprintf(stderr, "  AT (...) [RELATIVE [reference|PREVIOUS] | ABSOLUTE]\n");
      fprintf(stderr, "  {ROTATED {RELATIVE [reference|PREVIOUS] | ABSOLUTE} }\n");
      fprintf(stderr, "  {GROUP group_name}\n");
      fprintf(stderr, "  {EXTEND C_code}\n");
      fprintf(stderr, "  {JUMP [reference|PREVIOUS|MYSELF|NEXT] [ITERATE number_of_times | WHEN condition]\n");
      fprintf(stderr, "END\n");
      fprintf(stderr, "as well as '%%{ ... %%}' blocks.\n\n");
    }
#endif
    exit(1);
  }

  if (verbose) fprintf(stderr, "Starting to create C code %s\n", output_filename);
  cogen(output_filename, instrument_definition);
  if (verbose) fprintf(stderr, "Generated          C code %s from %s\n",
                       output_filename, instrument_definition->source);
  fprintf(stderr, "CFLAGS=%s\n", instrument_definition->dependency);
  exit(0);
}


int
yyerror(const char *s)
{
  print_error("ERROR: %s at line %d.\n", s, instr_current_line);
  return 0;
}


/*******************************************************************************
* Check that all formal parameters of a component definition are unique.
*******************************************************************************/
void
check_comp_formals(List deflist, List setlist, char *compname)
{
  Symtab formals;
  struct comp_iformal *formal;
  struct Symtab_entry *entry;
  List_handle liter;

  /* We check the uniqueness by adding all the formals to a symbol table with
     a dummy pointer value. Any formal parameter that already appears in the
     symbol table is an error. */
  formals = symtab_create();
  liter = list_iterate(deflist);
  while((formal = list_next(liter)))
  {
    if (!formal->id || !strlen(formal->id))
      print_error("ERROR: Definition parameter name %s is empty (length=0) "
      "in component %s\n", formal->id, compname);
    entry = symtab_lookup(formals, formal->id);
    if(entry != NULL)
      print_error("ERROR: Definition parameter name %s is used multiple times "
      "in component %s\n", formal->id, compname);
    else
      symtab_add(formals, formal->id, NULL);
  }
  list_iterate_end(liter);
  liter = list_iterate(setlist);
  while((formal = list_next(liter)))
  {
    if (!formal->id || !strlen(formal->id))
      print_error("ERROR: Setting parameter name %s is empty (length=0) "
      "in component %s\n", formal->id, compname);
    entry = symtab_lookup(formals, formal->id);
    if(entry != NULL)
      print_error("ERROR: Setting parameter name %s is used multiple times "
      "in component %s\n", formal->id, compname);
    else
      symtab_add(formals, formal->id, NULL);
  }
  list_iterate_end(liter);
  symtab_free(formals, NULL);
}


/*******************************************************************************
* Check that all formal parameters of an instrument definition are unique.
*******************************************************************************/
void
check_instrument_formals(List formallist, char *instrname)
{
  struct instr_formal *formal;
  List_handle liter;

  /* We check the uniqueness. Any formal parameter that already appears in the
     formal list is reported. */
  liter = list_iterate(formallist);
  while((formal = list_next(liter))) {
    if (!formal->id || !strlen(formal->id))
      continue;
      // print_error("ERROR: Instrument parameter name %s is empty (length=0) "
      // "in instrument %s\n", formal->id, instrname);
    if (strcmp(formal->id,"")) {
        /* find first definition of parameter */
        List_handle liter2;
        struct instr_formal *formal2;

        liter2 = list_iterate(formallist);
        while((formal2 = list_next(liter2))) {
        	if (formal != formal2 && strlen(formal2->id) && !strcmp(formal->id, formal2->id)) {
        		strcpy(formal2->id, "");  /* inactivate recurrent previous definition */
        		if (verbose) print_warn(NULL, "Instrument parameter name %s is used multiple times "
              "in instrument %s. Using last definition %s\n", formal->id, instrname,
              	formal->isoptional ? exp_tostring(formal->default_value) : "");
            break;
        	}
        }
    }
  }
  list_iterate_end(liter);
}

/*******************************************************************************
* Check the actual parameters to a component against the formal parameters.
*******************************************************************************/
void
comp_formals_actuals(struct comp_inst *comp, Symtab actuals)
{
  List_handle liter;
  struct comp_iformal *formal;
  struct Symtab_entry *entry;
  Symtab defpar, setpar;
  Symtab_handle siter;

  /* We need to check
     1. That all actual parameters correspond to formal parameters.
     2. That all formal parameters are assigned actual parameters. */

  /* First check the formal parameters one by one. */
  defpar = symtab_create();
  setpar = symtab_create();
  if (!comp || !comp->def) return;

  /* definition parameters */
  liter = list_iterate(comp->def->def_par);
  while((formal = list_next(liter)))
  {
    entry = symtab_lookup(actuals, formal->id);
    if(entry == NULL)
    {
      if(formal->isoptional)
      {
        /* Use default value for unassigned optional parameter */
        symtab_add(defpar, formal->id, formal->default_value);
      } else {
        print_error("ERROR: Unassigned DEFINITION parameter %s for component %s=%s() at line %s:%d. Please set its value.\n",
              formal->id, comp->name, comp->def->name,
              instr_current_filename, instr_current_line);
        symtab_add(defpar, formal->id, exp_number("0.0"));
      }
    } else {
      symtab_add(defpar, formal->id, entry->val);
      /* Ensure that the actual DEFINITION parameters are all values
         (identifiers, constant numbers, and constant strings). This is
         necessary to avoid duplication of computations or side effects in the
         expressions for the actual parameters, since DEFINITION parameters
         are assigned using #define's. */
      if(!exp_isvalue(entry->val))
      {
        print_warn(NULL, "Warning: Using DEFINITION parameter of component %s() (potential syntax error) at line %s:%d\n"
          "  %s=%s\n",
          comp->def->name, instr_current_filename, instr_current_line,
          formal->id, exp_tostring(entry->val));
      }
    }
  }
  list_iterate_end(liter);

  /* setting parameters */
  liter = list_iterate(comp->def->set_par);
  while((formal = list_next(liter)))
  {
    entry = symtab_lookup(actuals, formal->id);
    if(entry == NULL)
    {
      if(formal->isoptional)
      {
        /* Use default value for unassigned optional parameter */
        symtab_add(setpar, formal->id, formal->default_value);
      } else {
        print_error("ERROR: Unassigned SETTING parameter %s for component %s=%s() at line %s:%d. Please set its value.\n",
              formal->id, comp->name, comp->def->name,
              instr_current_filename, instr_current_line);
        symtab_add(setpar, formal->id, exp_number("0.0"));
      }
    } else {
      symtab_add(setpar, formal->id, entry->val);
    }
  }
  list_iterate_end(liter);

  /* Now check the actual parameters one by one. */
  siter = symtab_iterate(actuals);
  while((entry = symtab_next(siter)))
  {
    if(symtab_lookup(defpar, entry->name) == NULL &&
       symtab_lookup(setpar, entry->name) == NULL)
    {
      Symtab_handle siter2;
      struct Symtab_entry *entry2;

      fprintf(stderr, "\nERROR: Unmatched actual parameter %s for component %s=%s() at line %s:%d."
        "Please change its name to a valid one:\n",
        entry->name, comp->name, comp->def->name,
        instr_current_filename, instr_current_line);
      siter2 = symtab_iterate(defpar);
      fprintf(stderr,"  Definition parameters: ");
      char misspelled[256];
      strcpy(misspelled, "");
      while((entry2 = symtab_next(siter2))) {
        fprintf(stderr, "%s ", entry2->name);
        if (!strlen(misspelled) && (!strcasecmp(entry->name, entry2->name)
         ||  strcasestr(entry->name, entry2->name)
         ||  strcasestr(entry2->name, entry->name))) strcpy(misspelled, entry2->name);
      }
      symtab_iterate_end(siter2);
      siter2 = symtab_iterate(setpar);
      fprintf(stderr,"\n  Setting parameters: ");
      while((entry2 = symtab_next(siter2))) {
        fprintf(stderr, "%s ", entry2->name);
        if (!strlen(misspelled) && (!strcasecmp(entry->name, entry2->name)
         ||  strcasestr(entry->name, entry2->name)
         ||  strcasestr(entry2->name, entry->name))) strcpy(misspelled, entry2->name);
      }
      symtab_iterate_end(siter2);
      print_error("\n");
      if (strlen(misspelled))
      	fprintf(stderr, "Info:    '%s' parameter name used in instrument matches\n"
                        "         component %s=%s() parameter '%s' from library but\n"
                        "         may be misspelled. Check component instance.\n",
                        entry->name, comp->name, comp->def->name, misspelled);
    }
  }
  symtab_iterate_end(siter);
  comp->defpar = defpar;
  comp->setpar = setpar;
}


/*******************************************************************************
* This is the main entry point for reading a component. When a component
* definition is needed, this function is called with the name of the
* component. A map of previously read components is maintained. If a
* component definition (struct comp_def) is found, it is returned. Otherwise
* an attempt is made to read the component definition from a file with the
* same name as the component with added file extension ".comp".
* Reading is a nested yyparse() on the .comp file (see push_autoload in
* instrument.l), called from inside a grammar action of the outer parse.
* If for some reasons the component cannot be read, NULL is returned; else a
* pointer to a struct comp_def is returned. Since components definitions can
* be used multiple times, the returned structure is shared and should not be
* modified.
*******************************************************************************/
struct comp_def *
read_component(char *name)
{
  struct Symtab_entry *entry;

  /* Look for an existing definition for the component. */
  entry = symtab_lookup(read_components, name);
  if(entry != NULL)
  {
    return entry->val;    /* Return it if found. */
  }
  else
  {
    FILE *file;
    int err;

    /* Attempt to read definition from file components/<name>.com. */
    file = open_component_search(name);
    if(file == NULL)
    {
      print_error(
        "ERROR: Cannot find file containing definition of component '%s'.\n"
        "  Check the " MCCODE_LIBENV " library installation and environment variable\n"
        "  or copy the component definition file locally.\n  Current library search path: %s\n", name, get_sys_dir());
      exit(-1);;
    }
    push_autoload(file);
    /* Note: the str_dup copy of the file name is stored in codeblocks, and
       must not be freed. */
    instr_current_filename = component_pathname;
    instr_current_line = 1;
    err = yyparse();   /* Read definition from file. */
    if(err != 0)
      fatal_error("Errors encountered during autoload of component %s. The component definition has syntax errors.\n",
        name);
    fclose(file);
    /* Now check if the file contained the required component definition. */
    entry = symtab_lookup(read_components, name);
    if(entry != NULL)
    {
      return entry->val;
    }
    else
    {
      print_error("ERROR: Definition of component %s not found (file was found but does not contain the component definition).\n", name);
      exit(-1);
    }
  }
}
