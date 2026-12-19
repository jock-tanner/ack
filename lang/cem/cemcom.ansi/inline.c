/*
 * Inlining of small functions.
 *
 * A function declared inline whose body is a single "return expression;"
 * (or, for a void function, a single expression statement) is remembered as
 * an expression tree in which the parameters are replaced by placeholders.
 * A call of such a function is replaced by a copy of that tree with the
 * arguments substituted for the placeholders, when this is safe: the
 * arguments must be free of side effects, the body must not depend on
 * memory the arguments could change, and an argument used more than once
 * must be cheap to evaluate twice.  In all other cases the call remains.
 * The function itself is always generated as well.
 */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "parameters.h"
#include <alloc.h>
#include "idf.h"
#include "Lpars.h"
#include "level.h"
#include <flt_arith.h>
#include "arith.h"
#include "LLlex.h"
#include "align.h"
#include "stack.h"
#include "def.h"
#include "type.h"
#include "struct.h"
#include "label.h"
#include "expr.h"
#include "declar.h"
#include "declarator.h"
#include "decspecs.h"
#include "proto.h"
#include "error.h"
#include "ch3.h"
#include "ch3bin.h"
#include "inline.h"
#include <stdio.h>
#include <em.h>

extern char options[];
extern arith NewLocal(arith sz, int al, int regtype, int sc);
extern void FreeLocal(arith off);
extern struct type* func_type;

#define MAXP 8
#define MAXNAMES 16
#define MAXCOST 3 /* nodes of an argument that is used more than once */

#define MAXTMPS 64

#define KIND_RET  1
#define KIND_VOID 2

struct inl_name
{
	struct idf* idf;
	struct def* def;
};

struct inl_body
{
	struct expr* body;
	int kind;
	int nparams;
	int pure; /* the body has no side effects and reads nothing it writes */
	int puse[MAXP];
	int pcond[MAXP]; /* used only conditionally */
	int nnames;
	struct inl_name names[MAXNAMES];
};

/* state of the function being defined */
static int cand;
static int nstmt;
static int nparams;
static struct idf* pidf[MAXP];
static struct expr* saved;
static int saved_kind;
static struct inl_body work;
static int fail;
static arith tmps[MAXTMPS]; /* temporaries of the current statement */
static int ntmps;
static int cur_label; /* the saved body uses a string literal label */

static int is_assign(int op)
{
	switch (op)
	{
		case '=':
		case PLUSAB:
		case MINAB:
		case TIMESAB:
		case DIVAB:
		case MODAB:
		case LEFTAB:
		case RIGHTAB:
		case ANDAB:
		case XORAB:
		case ORAB:
		case PLUSPLUS:
		case MINMIN:
		case POSTINCR:
		case POSTDECR:
			return 1;
	}
	return 0;
}

void inl_begin(struct decspecs* ds, struct declarator* dc)
{
	struct decl_unary* du;
	struct proto* pl;
	struct idf* tmp[MAXP];
	int n = 0, i;

	cand = 0;
	saved = 0;
	nstmt = 0;
	cur_label = 0;
	ntmps = 0;
	fail = 0;
	if (!ds->ds_inline || options['N'] || dc->dc_formal != NO_PARAMS)
		return;
	for (du = dc->dc_decl_unary; du && du->du_fund != FUNCTION; du = du->next)
		;
	if (!du || !du->du_proto)
		return;
	if (func_type->tp_fund == STRUCT || func_type->tp_fund == UNION
	    || func_type->tp_fund == ARRAY || func_type->tp_fund == FUNCTION)
		return;
	if (func_type->tp_fund != VOID && func_type->tp_size <= 0)
		return;
	for (pl = du->du_proto; pl; pl = pl->next)
	{
		if (pl->pl_flag & PL_ELLIPSIS)
			return;
		if (pl->pl_flag & PL_VOID)
			continue;
		if (n >= MAXP || !pl->pl_idf || !pl->pl_idf->id_def)
			return;
		if (pl->pl_type->tp_fund == STRUCT || pl->pl_type->tp_fund == UNION
		    || pl->pl_type->tp_fund == FIELD || (pl->pl_type->tp_typequal & TQ_VOLATILE))
			return;
		tmp[n++] = pl->pl_idf;
	}
	/* the list is in reverse order */
	for (i = 0; i < n; i++)
		pidf[i] = tmp[n - 1 - i];
	nparams = n;
	memset(&work, 0, sizeof(work));
	cand = 1;
	work.pure = 1;
}

void inl_stmt(void)
{
	/* the temporaries of earlier statements are dead */
	while (ntmps > 0)
		FreeLocal(tmps[--ntmps]);
	if (cand)
		nstmt++;
}

void inl_decl(void)
{
	cand = 0;
}

static struct expr* save_copy(struct expr* e, int cond)
{
	struct expr* n;
	int i;

	if (e == NILEXPR)
		return e;
	n = new_expr();
	*n = *e;
	if (e->ex_flags & (EX_ERROR | EX_VOLATILE) || e->ex_type->tp_fund == FIELD)
	{
		fail = 1;
		return n;
	}
	switch (e->ex_class)
	{
		case Value:
			if (e->VL_CLASS == Name)
			{
				struct idf* idf = e->VL_IDF;
				struct def* def = idf->id_def;

				for (i = 0; i < nparams; i++)
					if (pidf[i] == idf)
						break;
				if (i < nparams)
				{
					if (!e->ex_lvalue || e->VL_VALUE != 0 || e->ex_type != def->df_type)
					{
						fail = 1;
						return n;
					}
					n->VL_CLASS = Param;
					n->VL_VALUE = i;
					work.puse[i]++;
					if (cond)
						work.pcond[i] = 1;
				}
				else
				{
					int k;

					if (!def || def->df_level != L_GLOBAL)
					{
						fail = 1;
						return n;
					}
					for (k = 0; k < work.nnames; k++)
						if (work.names[k].idf == idf)
							break;
					if (k == work.nnames)
					{
						if (k == MAXNAMES)
						{
							fail = 1;
							return n;
						}
						work.names[k].idf = idf;
						work.names[k].def = def;
						work.nnames++;
					}
				}
			}
			else if (e->VL_CLASS == Label)
				cur_label = 1;
			break;
		case String:
			n->SG_VALUE = malloc(e->SG_LEN ? e->SG_LEN : 1);
			memcpy(n->SG_VALUE, e->SG_VALUE, e->SG_LEN);
			break;
		case Float:
		case Type:
			break;
		case Oper:
		{
			int op = e->OP_OPER;
			int cl = cond, cr = cond;

			if (is_assign(op) || op == '(')
				work.pure = 0;
			if (op == AND || op == OR || op == '?')
				cr = 1;
			n->OP_LEFT = save_copy(e->OP_LEFT, cl);
			n->OP_RIGHT = save_copy(e->OP_RIGHT, cr);
			if (is_assign(op) && n->OP_LEFT && n->OP_LEFT->ex_class == Value
			    && n->OP_LEFT->VL_CLASS == Param)
				fail = 1;
			break;
		}
		default:
			fail = 1;
	}
	return n;
}

static void save(struct expr* e, int kind)
{
	if (!cand)
		return;
	if (saved)
	{
		cand = 0; /* a second return or expression statement */
		return;
	}
	if (kind == KIND_RET && func_type->tp_fund == VOID)
	{
		cand = 0;
		return;
	}
	if (kind == KIND_VOID && func_type->tp_fund != VOID)
	{
		cand = 0;
		return;
	}
	fail = 0;
	saved = save_copy(e, 0);
	saved_kind = kind;
	if (fail)
	{
		cand = 0;
		saved = 0;
	}
}

void inl_return(struct expr* expr)
{
	save(expr, KIND_RET);
}

void inl_exprstmt(struct expr* expr)
{
	save(expr, KIND_VOID);
}

void inl_end(struct idf* idf)
{
	if (cand && saved && nstmt == 1)
	{
		struct inl_body* b = (struct inl_body*)malloc(sizeof(struct inl_body));

		*b = work;
		b->body = saved;
		b->kind = saved_kind;
		b->nparams = nparams;
		idf->id_inline = b;
	}
	cand = 0;
	saved = 0;
}

/* ---- expansion ---- */

static int impure(struct expr* e)
{
	if (e == NILEXPR)
		return 0;
	if (e->ex_flags & (EX_SIDEEFFECTS | EX_VOLATILE | EX_ERROR))
		return 1;
	if (e->ex_class == Oper)
	{
		if (is_assign(e->OP_OPER) || e->OP_OPER == '(')
			return 1;
		return impure(e->OP_LEFT) || impure(e->OP_RIGHT);
	}
	return 0;
}

static int cost(struct expr* e)
{
	if (e == NILEXPR)
		return 0;
	if (e->ex_class == Oper)
		return 1 + cost(e->OP_LEFT) + cost(e->OP_RIGHT);
	return 1;
}

/* the value does not depend on the contents of memory */
static int independent(struct expr* e)
{
	switch (e->ex_class)
	{
		case Value:
			return e->VL_CLASS == Const || e->VL_CLASS == Label
			    || (e->VL_CLASS == Name && !e->ex_lvalue);
		case String:
		case Float:
			return 1;
		case Oper:
			if (e->OP_OPER == CAST && e->OP_LEFT == NILEXPR)
				return independent(e->OP_RIGHT);
			return 0;
	}
	return 0;
}

static void set_depth(struct expr* n)
{
	if (n->ex_class == Oper)
	{
		int l = n->OP_LEFT ? n->OP_LEFT->ex_depth : 0;
		int r = n->OP_RIGHT ? n->OP_RIGHT->ex_depth : 0;

		n->ex_depth = (l > r ? l : r) + 1;
		if (n->OP_OPER == '(')
			n->ex_depth = 50;
	}
}

static struct expr* dup(struct expr* e, struct expr** args)
{
	struct expr* n;

	if (e == NILEXPR)
		return e;
	if (e->ex_class == Value && e->VL_CLASS == Param)
		return dup(args[e->VL_VALUE], 0);
	n = new_expr();
	*n = *e;
	if (e->ex_class == Value && e->VL_CLASS == Name)
		e->VL_IDF->id_refs++;
	if (e->ex_class == String)
	{
		n->SG_VALUE = malloc(e->SG_LEN ? e->SG_LEN : 1);
		memcpy(n->SG_VALUE, e->SG_VALUE, e->SG_LEN);
	}
	else if (e->ex_class == Oper)
	{
		n->OP_LEFT = dup(e->OP_LEFT, args);
		n->OP_RIGHT = dup(e->OP_RIGHT, args);
		set_depth(n);
	}
	return n;
}

static struct expr* mkname(struct idf* idf, struct type* tp, struct expr* like)
{
	struct expr* n = new_expr();

	memset(n, 0, sizeof(*n));
	n->ex_file = like->ex_file;
	n->ex_line = like->ex_line;
	n->ex_type = tp;
	n->ex_lvalue = 1;
	n->ex_class = Value;
	n->VL_CLASS = Name;
	n->VL_IDF = idf;
	n->VL_VALUE = 0;
	return n;
}

void inl_expand(struct expr** expp)
{
	struct expr* e = *expp;
	struct expr* left;
	struct expr* r;
	struct expr* args[MAXP];
	struct expr* subst[MAXP];
	int need[MAXP];
	struct expr* pre = NILEXPR;
	int ntmp = 0;
	struct inl_body* b;
	struct idf* idf;
	struct def* def;
	struct expr* res;
	int n = 0, i, k;

	if (options['N'] || e == NILEXPR || e->ex_class != Oper || e->OP_OPER != '('
	    || (e->ex_flags & EX_ERROR))
		return;
	left = e->OP_LEFT;
	if (left == NILEXPR || !ISNAME(left) || left->VL_VALUE != 0)
		return;
	idf = left->VL_IDF;
	b = idf->id_inline;
	if (!b)
		return;
	def = idf->id_def;
	if (!def || def->df_type->tp_fund != FUNCTION)
		return;
	for (k = 0; k < b->nnames; k++)
		if (b->names[k].idf->id_def != b->names[k].def)
			return;
	/* the arguments, in order */
	for (r = e->OP_RIGHT; r; )
	{
		if (r->ex_class == Oper && r->OP_OPER == PARCOMMA)
		{
			n++;
			r = r->OP_LEFT;
		}
		else
		{
			n++;
			break;
		}
	}
	if (e->OP_RIGHT == NILEXPR)
		n = 0;
	if (n != b->nparams)
		return;
	i = n;
	for (r = e->OP_RIGHT; r && i > 0; )
	{
		if (r->ex_class == Oper && r->OP_OPER == PARCOMMA)
		{
			args[--i] = r->OP_RIGHT;
			r = r->OP_LEFT;
		}
		else
		{
			args[--i] = r;
			break;
		}
	}
	for (i = 0; i < n; i++)
	{
		struct expr* a = args[i];

		need[i] = impure(a) || (!b->pure && !independent(a))
		    || (b->puse[i] > 1 && cost(a) > MAXCOST);
		if (need[i])
		{
			struct type* tp = a->ex_type;

			/* the argument goes into a temporary */
			if (level < L_LOCAL || ntmps + ntmp >= MAXTMPS || (a->ex_flags & EX_ERROR)
			    || tp->tp_typequal || tp->tp_size <= 0 || tp->tp_fund == FIELD
			    || tp->tp_fund == STRUCT || tp->tp_fund == UNION || tp->tp_fund == ARRAY
			    || tp->tp_fund == FUNCTION || tp->tp_fund == VOID)
				return;
			ntmp++;
		}
	}
	/* a real call evaluates its arguments last to first; do the same */
	for (i = n - 1; i >= 0; i--)
	{
		struct expr* a = args[i];

		if (!need[i])
		{
			subst[i] = a;
			continue;
		}
		{
			struct type* tp = a->ex_type;
			struct idf* tidf = gen_idf();
			struct def* tdef = new_def();
			struct expr* lhs;

			memset(tdef, 0, sizeof(*tdef));
			tdef->df_level = level;
			tdef->df_type = tp;
			tdef->df_sc = AUTO;
			tdef->df_used = 1;
			tdef->df_address = NewLocal(tp->tp_size, tp->tp_align, -1, 0);
			tidf->id_def = tdef;
			tmps[ntmps++] = tdef->df_address;
			subst[i] = mkname(tidf, tp, a);
			lhs = mkname(tidf, tp, a);
			ch3asgn(&lhs, '=', dup(a, 0));
			if (pre == NILEXPR)
				pre = lhs;
			else
				ch3bin(&pre, ',', lhs);
		}
	}
	res = dup(b->body, subst);
	if (b->kind == KIND_VOID)
		ch3cast(&res, CAST, void_type);
	if (pre != NILEXPR)
	{
		ch3bin(&pre, ',', res);
		res = pre;
	}
	else if (b->kind == KIND_RET && res->ex_lvalue)
	{
		/* the value of the call is not an lvalue */
		struct expr* zero = intexpr((arith)0, INT);

		ch3bin(&zero, ',', res);
		res = zero;
	}
	free_expression(e);
	idf->id_refs--;
	*expp = res;
}

/* ---- deferred emission of static inline functions ----
 *
 * The EM text of a static inline function is collected in an em_code part
 * that is inserted into the output at the end of the translation unit, but
 * only if something still refers to the function (calls that were expanded
 * inline do not count).  A function whose body contains string literal
 * labels is always kept, because expanded copies refer to those labels.
 */

struct deferred
{
	struct deferred* next;
	struct idf* idf;
	int id;
	int keep;
};

static struct deferred* dlist;
static struct deferred* dcur;

void inl_defer_begin(struct decspecs* ds, struct idf* idf)
{
	struct deferred* d;

	dcur = 0;
	if (options['N'] || options['g'] || !ds->ds_inline || idf->id_def->df_sc != STATIC)
		return;
	d = (struct deferred*)malloc(sizeof(struct deferred));
	if (!d)
		return;
	d->idf = idf;
	d->id = C_getid();
	d->keep = 0;
	C_beginpart(d->id);
	dcur = d;
}

void inl_defer_end(void)
{
	struct deferred* d = dcur;

	if (!d)
		return;
	dcur = 0;
	C_endpart(d->id);
	d->keep = cur_label;
	d->next = dlist;
	dlist = d;
}

void inl_defer_flush(void)
{
	struct deferred *d, *next, *rev = 0;

	/* emit in definition order */
	for (d = dlist; d; d = next)
	{
		next = d->next;
		d->next = rev;
		rev = d;
	}
	dlist = 0;
	for (d = rev; d; d = next)
	{
		next = d->next;
		if (d->keep || d->idf->id_refs > 0)
			C_insertpart(d->id);
		free(d);
	}
}
