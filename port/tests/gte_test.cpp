/* Same pseudo-random inputs through the GTE on both host builds: the printed
 * values must be identical (see run_tests.sh). Results are printed as values,
 * never as raw bytes. */
#include <stdio.h>
#include <string.h>
#include "psx/types.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"
#include "psx/gtereg.h"
#include "psx/inline_c.h"
#include "psx/gtemac.h"

static unsigned int seed = 1;
static int rnd(int range) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 8) % (2 * range + 1)) - range; }
static void rvec(SVECTOR* v, int r) { v->vx = rnd(r); v->vy = rnd(r); v->vz = rnd(r); v->pad = 0; }
static void rmat(MATRIX* m)
{
	for (int i = 0; i < 9; i++) (&m->m[0][0])[i] = rnd(4096);
	m->t[0] = rnd(2000); m->t[1] = rnd(2000); m->t[2] = 3000 + rnd(2000);
}
static void pv(const char* n, const VECTOR* v) { printf("%s %d %d %d\n", n, (int)v->vx, (int)v->vy, (int)v->vz); }
static void ps(const char* n, const SVECTOR* v) { printf("%s %d %d %d\n", n, v->vx, v->vy, v->vz); }
static void pc(const char* n, const CVECTOR* c) { printf("%s %d %d %d %d\n", n, c->r, c->g, c->b, c->cd); }
static void pm(const char* n, const MATRIX* m)
{
	printf("%s", n);
	for (int i = 0; i < 9; i++) printf(" %d", (&m->m[0][0])[i]);
	printf("\n");
}
/* Screen coordinates: two halfwords, x first. */
static void pxy(const char* n, const void* p) { const unsigned short* s = (const unsigned short*)p; printf("%s %u %u\n", n, s[0], s[1]); }

int g_cfg_pgxpTextureCorrection;
extern "C" void PsyX_Log_Warning(const char*, ...) {}

int main()
{
	InitGeom();
	SetGeomOffset(160, 128);
	SetGeomScreen(256);

	for (int it = 0; it < 200; it++)
	{
		MATRIX m, m2, light, colour, out;
		SVECTOR v[3], sout;
		VECTOR vout, lv;
		CVECTOR in = { (u_char)(128 + rnd(127)), (u_char)(128 + rnd(127)), (u_char)(128 + rnd(127)), 0x2c }, col[3];
		long sxy[3], p, flag;
		int sz[4], tmp;

		printf("--- %d\n", it);
		rmat(&m); rmat(&m2); rmat(&light); rmat(&colour);
		for (int i = 0; i < 3; i++) rvec(&v[i], 1000);
		lv.vx = rnd(20000); lv.vy = rnd(20000); lv.vz = rnd(20000);

		SetRotMatrix(&m); SetTransMatrix(&m);
		printf("rtp %d\n", RotTransPers(&v[0], (int*)&sxy[0], &p, &flag));
		pxy("sxy", &sxy[0]);
		printf("rtp3 %d\n", RotTransPers3(&v[0], &v[1], &v[2], &sxy[0], &sxy[1], &sxy[2], &p, &flag));
		for (int i = 0; i < 3; i++) pxy("sxy", &sxy[i]);
		RotTrans(&v[1], &vout, &flag); pv("rottrans", &vout);
		ApplyMatrix(&m, &v[2], &vout); pv("apply", &vout);
		ApplyMatrixSV(&m, &v[2], &sout); ps("applysv", &sout);
		ApplyMatrixLV(&m, &lv, &vout); pv("applylv", &vout);
		MulMatrix0(&m, &m2, &out); pm("mul", &out);

		SetRotMatrix(&m);
		gte_ReadRotMatrix(&out); pm("readrot", &out);
		gte_ldv3(&v[0], &v[1], &v[2]);
		gte_rtpt();
		gte_nclip(); gte_stopz(&tmp); printf("nclip %d\n", tmp);
		gte_avsz3(); gte_stotz(&tmp); printf("otz %d\n", tmp);
		gte_stsz3(&sz[0], &sz[1], &sz[2]); printf("sz %d %d %d\n", sz[0], sz[1], sz[2]);
		gte_stsxy3(&sxy[0], &sxy[1], &sxy[2]);
		for (int i = 0; i < 3; i++) pxy("sxy3", &sxy[i]);
		gte_stlvnl(&vout); pv("mac", &vout);
		gte_stsv(&sout); ps("ir", &sout);

		SetColorMatrix(&colour); SetLightMatrix(&light);
		gte_SetBackColor(16, 32, 64);
		NormalColorCol(&v[0], &in, &col[0]); pc("ncc", &col[0]);
		gte_ldrgb(&in); gte_ldv3(&v[0], &v[1], &v[2]);
		gte_ncct();
		gte_strgb3(&col[0], &col[1], &col[2]);
		for (int i = 0; i < 3; i++) pc("ncct", &col[i]);
	}
	return 0;
}
