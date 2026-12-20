/*
 * (c) copyright 1987 by the Vrije Universiteit, Amsterdam, The Netherlands.
 * See the copyright notice in the ACK home directory, in the file "Copyright".
 */
/* $Id$ */
/* CODE FOR THE INITIALISATION OF GLOBAL VARIABLES */

{
#include	<assert.h>
#include    <stdlib.h>
#include	"parameters.h"
#ifndef	LINT
#include	<em.h>
#else
#include	"l_em.h"
#include	"l_lint.h"
#endif	/* LINT */
#include	<ack_string.h>
#include	<alloc.h>
#include	<assert.h>
#include    <string.h> 
#include	<flt_arith.h>
#include    "idf.h"
#include	"arith.h"
#include	"label.h"
#include	"expr.h"
#include	"type.h"
#include	"proto.h"
#include	"struct.h"
#include	"field.h"
#include	"Lpars.h"
#include	"sizes.h"
#include	"align.h"
#include	"level.h"
#include    "error.h"
#include	"def.h"
#include	"LLlex.h"
#include	"estack.h"
#include    "stack.h"
#include    "ch3.h"
#include    "decspecs.h"
#include    "ch3bin.h"
#include    "ch3mon.h"

#define con_nullbyte()	C_con_ucon("0", (arith)1)
#define aggregate_type(tp) ((tp)->tp_fund == ARRAY || (tp)->tp_fund == STRUCT)

/* Designated initializers.  The data is written as one forward stream, so
 * the designators of one aggregate must name its elements in increasing
 * order; the skipped elements are zero filled.
 */
#define MAXDESIG 8
struct desig
{
	int d_index; /* 1: [d_val], 0: .d_idf */
	arith d_val;
	struct idf* d_idf;
};
static struct desig dl[MAXDESIG];
static int ndl, dpos;
#define DREM() (ndl - dpos)

/* Compound literals: the object is a hidden local, initialized by a chain of
 * assignments; see complit below.
 */
#define CLMAXPATH 12
#define CLZEROMAX 64
struct clctx
{
	struct idf *obj;		/* the hidden object */
	struct type *tp;		/* type of this (sub)object */
	struct desig path[CLMAXPATH];	/* from the object to this one */
	int npath;
	struct sdef *sd;		/* next member of a struct */
	arith idx;			/* next element of an array */
	arith maxidx;
	int nitems, had_desig, bad;
	struct desig cur[CLMAXPATH];	/* the current item, below this one */
	int ncur;
	struct type *curtp;
	struct expr *items;
};

extern char options[];
static int gen_error;
static int pack_level;
struct e_stack *p_stack;

void gen_tpcheck(struct type **);
void gen_simple_exp(struct type **, struct expr **);
struct type **arr_elem(struct type **, struct e_stack *);
struct sdef *next_field(struct sdef *,struct e_stack *);
struct type **gen_tphead(struct type **, int);
struct type **gen_tpmiddle(void);
struct sdef *gen_align_to_next(struct e_stack *);
void gen_tpend(void);
static void finish_level(struct e_stack *);
static void add_desig(int, struct expr *, struct idf *);
static struct type **desig_head(struct type **, int);
static struct type **desig_middle(void);
static struct type **desig_array(struct e_stack *, struct desig *, arith);
static struct type **desig_struct(struct e_stack *, struct desig *, int);
static struct type **desig_union(struct e_stack *, struct desig *, int);
static struct type **desig_fail(struct e_stack *);
static struct type **desig_target(struct type **);
static void cl_begin(struct clctx *, struct type *);
static void cl_position(struct clctx *);
static void cl_assign(struct clctx *, struct expr *);
static void cl_sub_begin(struct clctx *, struct clctx *);
static void cl_sub_end(struct clctx *, struct clctx *);
static void cl_end(struct clctx *, struct expr **);
extern arith NewLocal(arith sz, int al, int regtype, int sc);
extern struct idf *gen_idf(void);
void check_and_pad(struct expr **, struct type **);
void pad(struct type *);
void check_ival(struct expr **, struct type *);
void ch_array(struct type **,	/* type tp = array of characters	*/
	struct expr *);
void str_cst(char *, int, int);
#ifndef NOBITFIELD
void put_bf(struct type *, arith );
#endif /* NOBITFIELD */
int zero_bytes(struct sdef *);
int valid_type(struct type *, char *);
void con_int(struct expr *);
void illegal_init_cst(struct expr *);
void too_many_initialisers(void);

}

/* initial_value recursively guides the initialisation expression.
 */
/* 3.5 */

initial_value(struct type **tpp; struct expr **expp;) :
	{ if (tpp) gen_tpcheck(tpp); }
[
		{ if (pack_level == 0) gen_error = 0; }
	assignment_expression(expp)
		{
#ifdef	LINT
			lint_expr(*expp, USED);
#endif	/* LINT */
			if ((*expp)->ex_type->tp_fund == ARRAY)
				array2pointer(*expp);
			if (tpp) {
				if (level >= L_LOCAL
				    || is_ld_cst(*expp)
				    || is_fp_cst(*expp)
				    || (*expp)->ex_class == String) {
					gen_simple_exp(tpp, expp);
					free_expression(*expp);
					*expp = 0;
				} else {
					expr_error(*expp,"illegal initialization");
					free_expression(*expp);
					*expp = 0;
				}
			}
		}
|
	initial_value_pack(tpp, expp)
]
;

initial_value_pack(struct type **tpp; struct expr **expp;)
:
	'{'
			{ if (pack_level == 0) gen_error = 0; pack_level++; }
	initial_value_list(tpp, expp)
			{ pack_level--;
			  if (!pack_level) {
				while (p_stack) {
					struct e_stack *p = p_stack->next;

					free_e_stack(p_stack);
					p_stack = p;
				}
			  }
			  if (pack_level < gen_error) gen_error = 0;
			}
	'}'
;

initial_value_list(struct type **tpp; struct expr **expp;)
	{ struct expr *e1;
	  struct type **tpp2 = 0;
	  int err_flag = gen_error;
	}
:
			{ ndl = dpos = 0; }
	designation?
			{ if (tpp) tpp2 = gen_tphead(tpp, 0);
			  else if (ndl) error("designator in a scalar initializer");
			}
	initial_value(tpp2, &e1)
			{ if (!tpp) init_expression(&expp, e1); }
	[%while (AHEAD != '}')		/* >>> conflict on ',' */
		','
			{ ndl = dpos = 0; }
		designation?
			{ if (tpp) tpp2 = gen_tpmiddle();
			  else if (ndl) error("designator in a scalar initializer");
			}
		initial_value(tpp2, &e1)
			{ if (!tpp) init_expression(&expp, e1); }
	]*
			{ if (tpp && ! err_flag) gen_tpend(); }
	','?				/* optional trailing comma */
;

designation
	{ struct expr *e; struct idf *idf; }
:
	[
		'[' constant_expression(&e) ']'
			{ add_desig(1, e, 0); }
	|
		'.' identifier(&idf)
			{ add_desig(0, 0, idf); }
	]+
	'='
;

/* 6.5.2.5: ( type-name ) { initializer-list }, inside a function */
complit(struct type *tp; struct expr **expp;)
	{ struct clctx cc; }
:
	{ cl_begin(&cc, tp); }
	'{' cl_items(&cc) '}'
	{ cl_end(&cc, expp); }
;

cl_items(struct clctx *c;) :
	cl_item(c)
	[%while (AHEAD != '}')
		','
		cl_item(c)
	]*
	','?
;

cl_item(struct clctx *c;)
	{ struct expr *e; struct clctx sub; }
:
		{ ndl = dpos = 0; }
	designation?
		{ cl_position(c); }
	[
		%if (DOT == '{')
		{ cl_sub_begin(c, &sub); }
		'{' cl_items(&sub) '}'
		{ cl_sub_end(c, &sub); }
	|
		assignment_expression(&e)
		{ cl_assign(c, e); }
	]
;

{
void gen_tpcheck(struct type **tpp)
{
	struct type *tp;

	if (gen_error) return;
	switch((tp = *tpp)->tp_fund) {
	case ARRAY:
		if (! valid_type(tp->tp_up, "array element"))
			gen_error = pack_level;
		break;
	case STRUCT:
		if (! valid_type(tp, "struct"))
			gen_error = pack_level;
		break;
	case UNION:
		if (! valid_type(tp, "union"))
			gen_error = pack_level;
		break;
	case ERRONEOUS:
		if (! gen_error) gen_error = pack_level;
		break;
	}
}

void gen_simple_exp(struct type **tpp, struct expr **expp)
{
	struct type *tp;

	if (gen_error) return;
	tp = *tpp;
	switch(tp->tp_fund) {
	case ARRAY:
		if ((*expp)->ex_class == String && tp->tp_up->tp_fund == CHAR) {
			ch_array(tpp,*expp);
			break;
		}
		/* Fall through */
	case UNION:
	case STRUCT:
		check_and_pad(expp, tpp);
		break;
	case ERRONEOUS:
	case FUNCTION:
	case VOID:
		gen_error = pack_level;
		break;
	default:
		check_ival(expp, tp);
		break;
	}
}

struct type **arr_elem(struct type **tpp, struct e_stack *p)
{
	struct type *tp = *tpp;

	if (tp->tp_up->tp_fund == CHAR && DOT == STRING && p->elem_count == 1) {
		p->nelem = 1;
		return tpp;
	}
	if (DOT == '{' || (! aggregate_type(tp->tp_up) && tp->tp_up->tp_fund != UNION))
		return &(tp->tp_up);
	return gen_tphead(&(tp->tp_up), 1);
}

struct sdef *next_field(struct sdef *sd,
	struct e_stack *p)
{
	if (sd->sd_sdef)
		p->bytes_upto_here += zero_bytes(sd);
	p->bytes_upto_here +=
		size_of_type(sd->sd_type, "selector");
	p->last_offset = sd->sd_offset;
	return sd->sd_sdef;
}

struct type **gen_tphead(struct type **tpp, int nest)
{
	struct type *tp = *tpp;
	struct e_stack *p;
	struct sdef *sd;

	if (tpp && *tpp == error_type) {
		gen_error = pack_level;
		return 0;
	}
	if (gen_error) return tpp;
	if (DREM() > 0) return desig_head(tpp, nest);
	if (tp->tp_fund == UNION) {
		/* Here, we saw a {, which could be the start of a union
		   initializer. It could, however, also be the start of the
		   initializer for the first union field ...
		*/
		sd = tp->tp_sdef;
		if (DOT != '{' &&
		    (aggregate_type(sd->sd_type) || 
		     sd->sd_type->tp_fund == UNION)) {
			/* In this case, assume that it is the start of the
			   initializer of the union field, so:
			*/
			return gen_tphead(&(tp->tp_sdef->sd_type), nest);
		}
	}
	p = new_e_stack();
	p->next = p_stack;
	p_stack = p;
	p->s_nested = nest;
	p->s_tpp = tpp;
	switch(tp->tp_fund) {
	case UNION:
		p->s_def = sd = tp->tp_sdef;
		p->bytes_upto_here = 0;
		return &(sd->sd_type);
	case ARRAY:
		p->nelem = -1;
		p->elem_count = 1;
		if (tp->tp_size != (arith) -1) {
			p->nelem = (tp->tp_size / tp->tp_up->tp_size);
		}
		return arr_elem(tpp, p);
	case STRUCT:
		p->s_def = sd = tp->tp_sdef;
		p->bytes_upto_here = 0;
		p->last_offset = -1;
#ifndef NOBITFIELD
		while (sd && is_anon_idf(sd->sd_idf)) {
			put_bf(sd->sd_type, (arith) 0);
			sd = next_field(sd, p);
		}
#endif
		if (! sd) {
			/* something wrong with this struct */
			gen_error = pack_level;
			p_stack = p->next;
			free_e_stack(p);
			return 0;
		}
		p->s_def = sd;
		if (DOT != '{' && aggregate_type(sd->sd_type)) {
			return gen_tphead(&(sd->sd_type), 1);
		}
		return &(sd->sd_type);
	case ERRONEOUS:
		if (! gen_error) gen_error = pack_level;
		/* fall through */
	default:
		p->nelem = 1;
		p->elem_count = 1;
		return tpp;
	}
}

struct type **gen_tpmiddle(void)
{
	struct type *tp;
	struct sdef *sd;
	struct e_stack *p = p_stack;

	if (gen_error) {
		if (p) return p->s_tpp;
		return 0;
	}
	if (DREM() > 0) return desig_middle();
again:
	tp = *(p->s_tpp);
	switch(tp->tp_fund) {
	case ERRONEOUS:
		if (! gen_error) gen_error = pack_level;
		return p->s_tpp;
	case UNION:
		sd = p->s_def;
		p->bytes_upto_here +=
			size_of_type(sd->sd_type, "selector");
		return p->s_tpp;
	default:
		if (p->elem_count == p->nelem && p->s_nested) {
			p = p->next;
			free_e_stack(p_stack);
			p_stack = p;
			goto again;
		}
		p->elem_count++;
		if (p->nelem >= 0 && p->elem_count > p->nelem) {
			too_many_initialisers();
			return p->s_tpp;
		}
		if (tp->tp_fund == ARRAY) {
			return arr_elem(p->s_tpp, p);
		}
		return p->s_tpp;
	case STRUCT:
		sd = gen_align_to_next(p);
		if (! sd) {
			while (p->bytes_upto_here++ < tp->tp_size)
				con_nullbyte();
			if (p->s_nested) {
				p = p->next;
				free_e_stack(p_stack);
				p_stack = p;
				goto again;
			}
			too_many_initialisers();
			return p->s_tpp;
		}
		if (DOT != '{' && aggregate_type(sd->sd_type)) {
			return gen_tphead(&(sd->sd_type), 1);
		}
		return &(sd->sd_type);
	}
}

struct sdef *gen_align_to_next(struct e_stack *p)
{
	struct sdef *sd = p->s_def;

	if (! sd) return sd;
#ifndef NOBITFIELD
	do {
		if (is_anon_idf(sd->sd_idf)) put_bf(sd->sd_type, (arith) 0);
#endif
		sd = next_field(sd, p);
#ifndef NOBITFIELD
	} while (sd && is_anon_idf(sd->sd_idf));
#endif
	p->s_def = sd;
	return sd;
}

static void finish_level(struct e_stack *p)
{
	struct type *tp = *(p->s_tpp);
	struct sdef *sd;

	switch(tp->tp_fund) {
	case UNION:
		sd = p->s_def;
		p->bytes_upto_here +=
			size_of_type(sd->sd_type, "selector");
		while (p->bytes_upto_here++ < tp->tp_size)
			con_nullbyte();
		break;
	case ARRAY:
		if (tp->tp_size == -1) {
			*(p->s_tpp) = construct_type(ARRAY, tp->tp_up,
				0, p->elem_count, NO_PROTO);
		}
		else {
			while (p->nelem-- > p->elem_count) {
				pad(tp->tp_up);
			}
		}
		break;
	case STRUCT:
		sd = gen_align_to_next(p);
		while (sd) {
			pad(sd->sd_type);
			if (sd->sd_sdef)
				p->bytes_upto_here += zero_bytes(sd);
			p->bytes_upto_here +=
				size_of_type(sd->sd_type, "selector");
			sd = sd->sd_sdef;
		}
		while (p->bytes_upto_here++ < tp->tp_size)
			con_nullbyte();
		break;
	}
}

void gen_tpend(void)
{
	struct e_stack *p = p_stack;
	int getout = 0;

	while (!getout && p) {
	    if (!gen_error)
		finish_level(p);
	    if (! p->s_nested) getout = 1;
	    p = p->next;
	    free_e_stack(p_stack);
	    p_stack = p;
	}
}

/*	check_and_pad() is given a simple initialisation expression
	where the type can be either a simple or an aggregate type.
	In the latter case, only the first member is initialised and
	the rest is zeroed.
*/
void check_and_pad(struct expr **expp, struct type **tpp)
{
	struct type *tp = *tpp;

	if (tp->tp_fund == ARRAY) {
		check_and_pad(expp, &(tp->tp_up));	/* first member	*/
		if (tp->tp_size == (arith)-1)
			/*	no size specified upto here: just
				set it to the size of one member.
			*/
			tp = *tpp = construct_type(ARRAY, tp->tp_up,
					0, (arith)1, NO_PROTO);
		else {
			int dim = tp->tp_size / tp->tp_up->tp_size;
			/* pad remaining members with zeroes */
			while (--dim > 0)
				pad(tp->tp_up);
		}
	}
	else
	if (tp->tp_fund == STRUCT) {
		struct sdef *sd = tp->tp_sdef;

		check_and_pad(expp, &(sd->sd_type));
		/* next selector is aligned by adding extra zeroes */
		if (sd->sd_sdef)
			zero_bytes(sd);
		while ( (sd = sd->sd_sdef)!=0) { /* pad remaining selectors	*/
			pad(sd->sd_type);
			if (sd->sd_sdef)
				zero_bytes(sd);
		}
	}
	else if (tp->tp_fund == UNION) {
		/* only the first selector can be initialized */
		struct sdef *sd = tp->tp_sdef;

		check_and_pad(expp, &(sd->sd_type));
	}
	else	/* simple type	*/
		check_ival(expp, tp);
}

/*	pad() fills an element of type tp with zeroes.
	If the element is an aggregate, pad() is called recursively.
*/
void pad(struct type *tpx)
{
	struct type *tp = tpx;
	arith sz = tp->tp_size;

	gen_tpcheck(&tpx);
	if (gen_error) return;
#ifndef NOBITFIELD
	if (tp->tp_fund == FIELD) {
		put_bf(tp, (arith)0);
		return;
	}
#endif /* NOBITFIELD */

	if (tp->tp_align >= word_align) while (sz >= word_size) {
		C_con_cst((arith) 0);
		sz -= word_size;
	}
	while (sz) {
		C_con_icon("0", (arith) 1);
		sz--;
	}
}

/*	check_ival() checks whether the initialisation of an element
	of a fundamental type is legal and, if so, performs the initialisation
	by directly generating the necessary code.
	No further comment is needed to explain the internal structure
	of this straightforward function.
*/
void check_ival(struct expr **expp, struct type *tp)
{
	/*	The philosophy here is that ch3cast puts an explicit
		conversion node in front of the expression if the types
		are not compatible.  In this case, the initialisation
		expression is no longer a constant.
	*/
	struct expr *expr = *expp;
	
	switch (tp->tp_fund) {
	case CHAR:
	case SHORT:
	case INT:
	case LONG:
	case LNGLNG:
	case ENUM:
	case POINTER:
		ch3cast(expp, '=', tp);
		expr = *expp;
#ifdef DEBUG
		print_expr("init-expr after cast", expr);
#endif /* DEBUG */
		if (!is_ld_cst(expr))
			illegal_init_cst(expr);
		else
		if (expr->VL_CLASS == Const)
			con_int(expr);
		else
		if (expr->VL_CLASS == Name) {
			struct idf *idf = expr->VL_IDF;

			if (idf->id_def->df_level >= L_LOCAL
			    && idf->id_def->df_sc != GLOBAL
			    && idf->id_def->df_sc != EXTERN) {
				illegal_init_cst(expr);
			}
			else	/* e.g., int f(); int p = f; */
			if (idf->id_def->df_type->tp_fund == FUNCTION)
				C_con_pnam(idf->id_text);
			else	/* e.g., int a; int *p = &a; */
				C_con_dnam(idf->id_text, (arith)expr->VL_VALUE);
		}
		else {
			assert(expr->VL_CLASS == Label);
			C_con_dlb(expr->VL_LBL, (arith)expr->VL_VALUE);
		}
		break;
	case FLOAT:
	case DOUBLE:
	case LNGDBL:
		ch3cast(expp, '=', tp);
		expr = *expp;
#ifdef DEBUG
		print_expr("init-expr after cast", expr);
#endif /* DEBUG */
		if (expr->ex_class == Float) {
			char buf[FLT_STRLEN];

			flt_flt2str(&(expr->FL_ARITH), buf, FLT_STRLEN);
			C_con_fcon(buf, expr->ex_type->tp_size);
		}
#ifdef NOTDEF

Coercion from int to float is now always done compile time.
This, to accept declarations like
double	x = -(double)1;
and also to prevent runtime coercions for compile-time constants.

		else
		if (expr->ex_class == Oper && expr->OP_OPER == INT2FLOAT) {
			/* float f = 1; */
			expr = expr->OP_RIGHT;
			if (is_cp_cst(expr))
				C_con_fcon(long2str((long)expr->VL_VALUE, 10),
					tp->tp_size);
			else 
				illegal_init_cst(expr);
		}
#endif /* NOTDEF */
		else
			illegal_init_cst(expr);
		break;

#ifndef NOBITFIELD
	case FIELD:
		ch3cast(expp, '=', tp->tp_up);
		expr = *expp;
#ifdef DEBUG
		print_expr("init-expr after cast", expr);
#endif /* DEBUG */
		if (is_cp_cst(expr))
			put_bf(tp, (arith)expr->VL_VALUE);
		else
			illegal_init_cst(expr);
		break;
#endif /* NOBITFIELD */

	case ERRONEOUS:
		if (! gen_error) gen_error = pack_level;
		/* fall through */
	case VOID:
		break;
	default:
		crash("check_ival");
		/*NOTREACHED*/
	}
}

/*	ch_array() initialises an array of characters when given
	a string constant.
	Alignment is taken care of.
*/
void ch_array(struct type **tpp,	/* type tp = array of characters	*/
	struct expr *ex)
{
	struct type *tp = *tpp;
	int length = ex->SG_LEN, i;
	char *to, *from, *s;

	assert(ex->ex_class == String);
	if (tp->tp_size == (arith)-1) {
		/* set the dimension	*/
		tp = *tpp = construct_type(ARRAY, tp->tp_up, 0, (arith)length, NO_PROTO);
	}
	else {
		arith dim = tp->tp_size / tp->tp_up->tp_size;

#ifdef LINT
		if (length == dim + 1) {
			    expr_warning(ex, "array is not null-terminated");
		} else
#endif
		if (length > dim + 1) {
			expr_strict(ex, "too many initializers");
		}
		length = dim;
	}
	/* throw out the characters of the already prepared string	*/
	s = calloc((unsigned) (length), 1);
	i = length <= ex->SG_LEN ? length : ex->SG_LEN;
	to = s; from = ex->SG_VALUE;
	while(--i >= 0) {
		*to++ = *from++;
	}
	free(ex->SG_VALUE);
	str_cst(s, length, 0);		/* a string, but not in rom */
	free(s);
}

/*	As long as some parts of the pipeline cannot handle very long string
	constants, string constants are written out in chunks
*/
void str_cst(char *str, int len, int inrom)
{
	int chunksize = ((127 + (int) word_size) / (int) word_size) * (int) word_size;

	while (len > chunksize) {
		if (inrom)
			C_rom_scon(str, (arith) chunksize);
		else	C_con_scon(str, (arith) chunksize);
		len -= chunksize;
		str += chunksize;
	}
	if (inrom)
		C_rom_scon(str, (arith) len);
	else	C_con_scon(str, (arith) len);
}

#ifndef NOBITFIELD
/*	put_bf() takes care of the initialisation of (bit-)field
	selectors of a struct: each time such an initialisation takes place,
	put_bf() is called instead of the normal code generating routines.
	Put_bf() stores the given integral value into "field" and
	"throws" the result of "field" out if the current selector
	is the last of this number of fields stored at the same address.
*/
void put_bf(struct type *tp, arith val)
{
	static long field = (arith)0;
	static arith offset = (arith)-1;
	struct field *fd = tp->tp_field;
	struct sdef *sd =  fd->fd_sdef;
	static struct expr exp;

	assert(sd);
	if (offset == (arith)-1) {
		/* first bitfield in this field	*/
		offset = sd->sd_offset;
		exp.ex_type = tp->tp_up;
		exp.ex_class = Value;
		exp.VL_CLASS = Const;
	}
	if (val != 0)	/* insert the value into "field"	*/
		field |= (val & fd->fd_mask) << fd->fd_shift;
	if (sd->sd_sdef == 0 || sd->sd_sdef->sd_offset != offset) {
		/* the selector was the last stored at this address	*/
		exp.VL_VALUE = (writh)field;
		con_int(&exp);
		field = (arith)0;
		offset = (arith)-1;
	}
}
#endif /* NOBITFIELD */

int zero_bytes(struct sdef *sd)
{
	/*	fills the space between a selector of a struct
		and the next selector of that struct with zero-bytes.
	*/
	int n = sd->sd_sdef->sd_offset - sd->sd_offset -
		size_of_type(sd->sd_type, "struct member");
	int count = n;

	while (n-- > 0)
		con_nullbyte();
	return count;
}

int valid_type(struct type *tp, char *str)
{
	assert(tp!=(struct type *)0);
	if (tp->tp_size < 0) {
		error("size of %s unknown", str);
		return 0;
	}
	return 1;
}

void con_int(struct expr *ex)
{
	struct type *tp = ex->ex_type;

	assert(is_cp_cst(ex));
	if (tp->tp_unsigned)
		C_con_ucon(writh2str(ex->VL_VALUE, 1), tp->tp_size);
	else if (tp->tp_size == word_size)
		C_con_cst((arith)ex->VL_VALUE);
	else
		C_con_icon(writh2str(ex->VL_VALUE, 0), tp->tp_size);
}

void illegal_init_cst(struct expr *ex)
{
	expr_error(ex, "illegal initialization constant");
	gen_error = pack_level;
}

void too_many_initialisers(void)
{
	error("too many initializers");
	gen_error = pack_level;
}

static void add_desig(int is_index, struct expr *e, struct idf *idf)
{
	struct desig *d;

	if (ndl >= MAXDESIG) {
		error("too many nested designators");
		if (e) free_expression(e);
		return;
	}
	d = &dl[ndl++];
	d->d_index = is_index;
	d->d_val = 0;
	d->d_idf = idf;
	if (e) {
		if (is_ld_cst(e))
			d->d_val = e->VL_VALUE;
		free_expression(e);
	}
}

static struct type **desig_fail(struct e_stack *p)
{
	gen_error = pack_level;
	dpos = ndl;
	if (p) {
		p->nelem = 1;
		p->elem_count = 1;
		return p->s_tpp;
	}
	return 0;
}

/*	The element is selected; go on with the remaining designators, or
	with the value itself.
*/
static struct type **desig_target(struct type **tpp)
{
	if (DREM() > 0)
		return gen_tphead(tpp, 1);
	if (DOT != '{' && (aggregate_type(*tpp)))
		return gen_tphead(tpp, 1);
	return tpp;
}

static struct type **desig_head(struct type **tpp, int nest)
{
	struct type *tp = *tpp;
	struct e_stack *p = new_e_stack();
	struct desig *d = &dl[dpos++];

	p->next = p_stack;
	p_stack = p;
	p->s_nested = nest;
	p->s_tpp = tpp;
	p->s_def = 0;
	switch (tp->tp_fund) {
	case ARRAY:
		if (!d->d_index) {
			error("field designator for an array");
			return desig_fail(p);
		}
		p->nelem = -1;
		if (tp->tp_size != (arith)-1)
			p->nelem = tp->tp_size / tp->tp_up->tp_size;
		p->elem_count = 1;
		return desig_array(p, d, 0);
	case STRUCT:
		if (d->d_index) {
			error("array designator for a struct");
			return desig_fail(p);
		}
		p->s_def = tp->tp_sdef;
		p->bytes_upto_here = 0;
		p->last_offset = -1;
		return desig_struct(p, d, 1);
	case UNION:
		if (d->d_index) {
			error("array designator for a union");
			return desig_fail(p);
		}
		p->s_def = tp->tp_sdef;
		p->bytes_upto_here = 0;
		return desig_union(p, d, 1);
	default:
		error("designator for a scalar");
		return desig_fail(p);
	}
}

static int desig_matches(struct e_stack *p, struct desig *d)
{
	switch ((*(p->s_tpp))->tp_fund) {
	case ARRAY:
		return d->d_index && d->d_val == p->elem_count - 1;
	case STRUCT:
	case UNION:
		return !d->d_index && p->s_def && p->s_def->sd_idf == d->d_idf;
	}
	return 0;
}

static struct type **desig_middle(void)
{
	struct e_stack *ents[MAXDESIG + 2];
	struct e_stack *p;
	int n = 0, level, k;
	struct desig *d;

	/* the aggregates that are being initialized, outermost first */
	for (p = p_stack; p; p = p->next) {
		if (n >= MAXDESIG + 2)
			break;
		ents[n++] = p;
		if (!p->s_nested)
			break;
	}
	for (k = 0; k < n / 2; k++) {
		p = ents[k];
		ents[k] = ents[n - 1 - k];
		ents[n - 1 - k] = p;
	}
	/* a designator that names the element being initialized goes on in it */
	level = 0;
	k = 0;
	while (level + 1 < n && k + 1 < DREM() && desig_matches(ents[level], &dl[dpos + k])) {
		level++;
		k++;
	}
	dpos += k;
	while (p_stack != ents[level]) {
		struct e_stack *nx = p_stack->next;

		finish_level(p_stack);
		free_e_stack(p_stack);
		p_stack = nx;
	}
	p = p_stack;
	d = &dl[dpos++];
	switch ((*(p->s_tpp))->tp_fund) {
	case ARRAY:
		if (!d->d_index) {
			error("field designator for an array");
			return desig_fail(p);
		}
		return desig_array(p, d, p->elem_count);
	case STRUCT:
		if (d->d_index) {
			error("array designator for a struct");
			return desig_fail(p);
		}
		return desig_struct(p, d, 0);
	default:
		error("designator out of order or repeated (not supported)");
		return desig_fail(p);
	}
}

/*	done is the number of elements that are complete */
static struct type **desig_array(struct e_stack *p, struct desig *d, arith done)
{
	struct type *tp = *(p->s_tpp);
	arith k = d->d_val, i;

	if (k < 0 || (p->nelem >= 0 && k >= p->nelem)) {
		error("array designator out of range");
		return desig_fail(p);
	}
	if (k < done) {
		error("designator out of order or repeated (not supported)");
		return desig_fail(p);
	}
	for (i = done; i < k; i++)
		pad(tp->tp_up);
	p->elem_count = k + 1;
	return desig_target(&(tp->tp_up));
}

static struct type **desig_struct(struct e_stack *p, struct desig *d, int first)
{
	struct type *tp = *(p->s_tpp);
	struct sdef *sd, *start, *t;

	for (sd = tp->tp_sdef; sd; sd = sd->sd_sdef)
		if (sd->sd_type->tp_fund == FIELD) {
			error("designators in a struct with bit-fields are not supported");
			return desig_fail(p);
		}
	start = first ? p->s_def : gen_align_to_next(p);
	for (t = start; t && t->sd_idf != d->d_idf; t = t->sd_sdef)
		;
	if (!t) {
		for (sd = tp->tp_sdef; sd && sd->sd_idf != d->d_idf; sd = sd->sd_sdef)
			;
		if (sd)
			error("designator out of order or repeated (not supported)");
		else
			error("%s is not a member of the struct", d->d_idf->id_text);
		return desig_fail(p);
	}
	for (sd = start; sd != t; ) {
		pad(sd->sd_type);
		sd = next_field(sd, p);
	}
	p->s_def = t;
	return desig_target(&(t->sd_type));
}

static struct type **desig_union(struct e_stack *p, struct desig *d, int first)
{
	struct type *tp = *(p->s_tpp);
	struct sdef *t;

	for (t = tp->tp_sdef; t && t->sd_idf != d->d_idf; t = t->sd_sdef)
		;
	if (!t) {
		error("%s is not a member of the union", d->d_idf->id_text);
		return desig_fail(p);
	}
	p->s_def = t;
	p->bytes_upto_here = 0;
	return desig_target(&(t->sd_type));
}

/* ---- compound literals ---- */

static struct expr *cl_name(struct idf *idf, struct type *tp)
{
	struct expr *n = new_expr();

	memset(n, 0, sizeof(*n));
	n->ex_file = dot.tk_file;
	n->ex_line = dot.tk_line;
	n->ex_type = tp;
	n->ex_lvalue = tp->tp_fund != ARRAY && tp->tp_fund != FUNCTION;
	n->ex_class = Value;
	n->VL_CLASS = Name;
	n->VL_IDF = idf;
	n->VL_VALUE = 0;
	return n;
}

static void cl_append(struct expr **chain, struct expr *e)
{
	if (*chain)
		ch3bin(chain, ',', e);
	else
		*chain = e;
}

/* an lvalue for the object, followed by the steps a and then b */
static struct expr *cl_lv(struct clctx *c, struct desig *a, int na, struct desig *b, int nb)
{
	struct expr *e = cl_name(c->obj, c->obj->id_def->df_type);
	int i;

	for (i = 0; i < na + nb; i++) {
		struct desig *d = i < na ? &a[i] : &b[i - na];

		if (d->d_index)
			ch3bin(&e, '[', intexpr(d->d_val, INT));
		else
			ch3sel(&e, '.', d->d_idf);
	}
	return e;
}

static arith cl_nelem(struct type *tp)
{
	if (tp->tp_size < 0)
		return -1;
	return tp->tp_size / tp->tp_up->tp_size;
}

static void cl_begin(struct clctx *c, struct type *tp)
{
	struct def *df = new_def();

	memset(c, 0, sizeof(*c));
	memset(df, 0, sizeof(*df));
	/* an automatic object is in the stack space */
	if (options['k'] && tp->tp_fund != FUNCTION)
		tp = stack_type(tp);
	c->obj = gen_idf();
	df->df_level = level;
	df->df_type = tp;
	df->df_sc = AUTO;
	df->df_used = 1;
	c->obj->id_def = df;
	c->tp = tp;
	if (tp->tp_fund == STRUCT || tp->tp_fund == UNION)
		c->sd = tp->tp_sdef;
	if (tp->tp_fund == FUNCTION || tp->tp_fund == VOID || tp->tp_fund == ERRONEOUS
	    || (tp->tp_size < 0 && tp->tp_fund != ARRAY)) {
		error("compound literal of an incomplete type");
		c->bad = 1;
	}
	if (level < L_LOCAL) {
		error("compound literal outside a function is not supported");
		c->bad = 1;
	}
}

static struct sdef *cl_skip_anon(struct sdef *sd)
{
	while (sd && is_anon_idf(sd->sd_idf))
		sd = sd->sd_sdef;
	return sd;
}

/* find the item that is initialized next, or the one that is designated */
static void cl_position(struct clctx *c)
{
	struct type *t = c->tp;
	struct sdef *sd;
	arith n;
	int i;

	c->ncur = 0;
	c->curtp = 0;
	if (c->bad) {
		ndl = dpos = 0;
		return;
	}
	if (ndl > 0) {
		c->had_desig = 1;
		for (i = 0; i < ndl; i++) {
			struct desig *d = &dl[i];

			if (c->npath + c->ncur >= CLMAXPATH) {
				error("designators nested too deep");
				goto fail;
			}
			if (t->tp_fund == ARRAY) {
				if (!d->d_index) {
					error("field designator for an array");
					goto fail;
				}
				n = cl_nelem(t);
				if (d->d_val < 0 || (n >= 0 && d->d_val >= n)) {
					error("array designator out of range");
					goto fail;
				}
				c->cur[c->ncur++] = *d;
				if (i == 0) {
					c->idx = d->d_val + 1;
					if (c->idx > c->maxidx)
						c->maxidx = c->idx;
				}
				t = t->tp_up;
			}
			else if (t->tp_fund == STRUCT || t->tp_fund == UNION) {
				if (d->d_index) {
					error("array designator for a struct or union");
					goto fail;
				}
				for (sd = t->tp_sdef; sd && sd->sd_idf != d->d_idf; sd = sd->sd_sdef)
					;
				if (!sd) {
					error("%s is not a member", d->d_idf->id_text);
					goto fail;
				}
				c->cur[c->ncur++] = *d;
				if (i == 0)
					c->sd = cl_skip_anon(sd->sd_sdef);
				t = sd->sd_type;
			}
			else {
				error("designator for a scalar");
				goto fail;
			}
		}
		c->curtp = t;
		ndl = dpos = 0;
		c->nitems++;
		return;
	fail:
		ndl = dpos = 0;
		c->curtp = 0;
		c->nitems++;
		return;
	}
	switch (t->tp_fund) {
	case ARRAY:
		n = cl_nelem(t);
		if (n >= 0 && c->idx >= n) {
			error("too many initializers");
			break;
		}
		c->cur[c->ncur].d_index = 1;
		c->cur[c->ncur].d_val = c->idx;
		c->cur[c->ncur].d_idf = 0;
		c->ncur++;
		c->idx++;
		if (c->idx > c->maxidx)
			c->maxidx = c->idx;
		c->curtp = t->tp_up;
		break;
	case STRUCT:
		sd = cl_skip_anon(c->sd);
		if (!sd) {
			error("too many initializers");
			break;
		}
		c->cur[c->ncur].d_index = 0;
		c->cur[c->ncur].d_idf = sd->sd_idf;
		c->ncur++;
		c->sd = sd->sd_sdef;
		c->curtp = sd->sd_type;
		break;
	case UNION:
		if (c->nitems > 0 || !c->sd) {
			error("too many initializers");
			break;
		}
		c->cur[c->ncur].d_index = 0;
		c->cur[c->ncur].d_idf = c->sd->sd_idf;
		c->ncur++;
		c->curtp = c->sd->sd_type;
		break;
	default:
		if (c->nitems > 0) {
			error("too many initializers");
			break;
		}
		c->curtp = t;
		break;
	}
	c->nitems++;
}

static void cl_assign(struct clctx *c, struct expr *e)
{
	struct expr *lv;
	struct type *t = c->curtp;

	if (!t || c->bad) {
		free_expression(e);
		return;
	}
	if (e->ex_class == String && c->tp->tp_fund == ARRAY && c->tp->tp_up->tp_fund == CHAR
	    && c->nitems == 1 && c->ncur == 1 && !c->had_desig) {
		/* char a[] = { "string" }: the string initializes the array */
		arith n = cl_nelem(c->tp);

		c->ncur = 0;
		t = c->curtp = c->tp;
		if (n < 0) {
			c->maxidx = e->SG_LEN;
			c->nitems = (int)c->maxidx;
		}
		else if (e->SG_LEN >= n)
			c->nitems = (int)n;
	}
	if (t->tp_fund == ARRAY) {
		if (e->ex_class == String && t->tp_up->tp_fund == CHAR) {
			arith i, n = cl_nelem(t);

			if (n >= 0 && e->SG_LEN - 1 > n)
				error("string is too long for the array");
			for (i = 0; i < e->SG_LEN && (n < 0 || i < n); i++) {
				struct desig st;
				struct expr *v = intexpr((arith)(e->SG_VALUE[i] & 0xFF), INT);

				st.d_index = 1;
				st.d_val = i;
				st.d_idf = 0;
				lv = cl_lv(c, c->path, c->npath, c->cur, c->ncur);
				ch3bin(&lv, '[', intexpr(i, INT));
				ch3asgn(&lv, '=', v);
				cl_append(&c->items, lv);
				(void)st;
			}
			free_expression(e);
			return;
		}
		error("braces are required around an array initializer");
		free_expression(e);
		return;
	}
	if (e->ex_type->tp_fund == ARRAY)
		array2pointer(e);
	lv = cl_lv(c, c->path, c->npath, c->cur, c->ncur);
	ch3asgn(&lv, '=', e);
	cl_append(&c->items, lv);
}

static void cl_sub_begin(struct clctx *c, struct clctx *sub)
{
	memset(sub, 0, sizeof(*sub));
	sub->obj = c->obj;
	if (!c->curtp || c->npath + c->ncur > CLMAXPATH) {
		sub->bad = 1;
		sub->tp = int_type;
		return;
	}
	sub->tp = c->curtp;
	memcpy(sub->path, c->path, c->npath * sizeof(struct desig));
	memcpy(sub->path + c->npath, c->cur, c->ncur * sizeof(struct desig));
	sub->npath = c->npath + c->ncur;
	if (sub->tp->tp_fund == STRUCT || sub->tp->tp_fund == UNION)
		sub->sd = sub->tp->tp_sdef;
	if (sub->tp->tp_size < 0) {
		error("compound literal of an incomplete type");
		sub->bad = 1;
	}
}

/* zero every scalar below the object at path/n (of type tp) */
static void cl_zero(struct clctx *c, struct desig *path, int n, struct type *tp,
		    struct expr **chain, int *budget)
{
	struct sdef *sd;
	arith i, cnt;

	if (n >= CLMAXPATH)
		return;
	switch (tp->tp_fund) {
	case STRUCT:
		for (sd = tp->tp_sdef; sd; sd = sd->sd_sdef) {
			if (is_anon_idf(sd->sd_idf))
				continue;
			path[n].d_index = 0;
			path[n].d_idf = sd->sd_idf;
			cl_zero(c, path, n + 1, sd->sd_type, chain, budget);
		}
		break;
	case UNION:
		if ((sd = tp->tp_sdef) != 0) {
			path[n].d_index = 0;
			path[n].d_idf = sd->sd_idf;
			cl_zero(c, path, n + 1, sd->sd_type, chain, budget);
		}
		break;
	case ARRAY:
		cnt = cl_nelem(tp);
		for (i = 0; i < cnt; i++) {
			path[n].d_index = 1;
			path[n].d_val = i;
			path[n].d_idf = 0;
			cl_zero(c, path, n + 1, tp->tp_up, chain, budget);
		}
		break;
	default:
		if (--*budget < 0) {
			if (*budget == -1)
				error("compound literal too large to zero fill; give every member a value");
			return;
		}
		{
			struct expr *lv = cl_lv(c, path, n, 0, 0);

			ch3asgn(&lv, '=', intexpr((arith)0, INT));
			cl_append(chain, lv);
		}
	}
}

/* the code for the subobject: zeroing if the list is incomplete, then the items */
static struct expr *cl_finish(struct clctx *c)
{
	struct expr *chain = 0;
	struct type *tp = c->tp;
	arith total = -1;
	int complete;

	if (c->bad)
		return 0;
	if (tp->tp_fund == ARRAY && tp->tp_size < 0) {
		if (c->maxidx == 0) {
			error("compound literal of an incomplete type");
			return 0;
		}
		c->tp = tp = construct_type(ARRAY, tp->tp_up, 0, c->maxidx, NO_PROTO);
	}
	if (tp->tp_fund == ARRAY)
		total = cl_nelem(tp);
	else if (tp->tp_fund == STRUCT) {
		struct sdef *sd;

		total = 0;
		for (sd = tp->tp_sdef; sd; sd = sd->sd_sdef)
			if (!is_anon_idf(sd->sd_idf))
				total++;
	}
	else
		total = 1;
	complete = tp->tp_fund == UNION || (!c->had_desig && c->nitems == total);
	if (!complete) {
		struct desig path[CLMAXPATH];
		int budget = CLZEROMAX;

		memcpy(path, c->path, c->npath * sizeof(struct desig));
		cl_zero(c, path, c->npath, tp, &chain, &budget);
	}
	if (c->items)
		cl_append(&chain, c->items);
	return chain;
}

static void cl_sub_end(struct clctx *c, struct clctx *sub)
{
	struct expr *ch = cl_finish(sub);

	if (ch && !c->bad)
		cl_append(&c->items, ch);
}

static void cl_end(struct clctx *c, struct expr **expp)
{
	struct expr *chain = cl_finish(c);
	struct expr *addr;
	struct def *df = c->obj->id_def;

	if (c->bad || !chain) {
		*expp = intexpr((arith)0, INT);
		return;
	}
	df->df_type = c->tp;
	df->df_address = NewLocal(c->tp->tp_size, c->tp->tp_align, -1, 0);
	/* *(chain, &object): the value is an lvalue and has an address */
	addr = cl_name(c->obj, c->tp);
	ch3mon(ADDRESSOF, &addr);
	ch3bin(&chain, ',', addr);
	ch3mon('*', &chain);
	*expp = chain;
}
}
