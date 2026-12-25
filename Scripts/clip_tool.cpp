// clip_tool.cpp - clothing test for the skinned characters, driven by Scripts/clip_test.py (which also compiles it).
//   clip_tool test   <mesh.bin> <poses.txt> <out.txt> [cull 0/1]   penetration per part and clip; with cull=1 also the triangles that never show
//   clip_tool render <mesh.bin> <poses.txt> <out.raw> <clip> <index> <yaw> <W> <H> <cm per px> <cx> <cz>
// A surface that was covered in the bind pose (the body under a sleeve, trousers under a tunic) must not come out through its cover when the bones move.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <algorithm>
#include <thread>
#include <atomic>
#include <array>
#include <fstream>
#include <sstream>
struct V3 { float x, y, z; };
static V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static V3 nrm(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-9f ? a * (1 / l) : V3{ 0, 0, 1 }; }
static float ax(V3 a, int k) { return k == 0 ? a.x : k == 1 ? a.y : a.z; }

struct Mesh { int nv = 0, nt = 0; std::vector<V3> P, N; std::vector<int> bi; std::vector<float> bw; std::vector<int> sid, part; std::vector<int> T, mat; std::vector<float> fin; std::vector<std::string> bones, parts; };
static bool load(const char* f, Mesh& m)
{
	FILE* h = fopen(f, "rb"); if (!h) return false;
	auto I = [&]() { int v; fread(&v, 4, 1, h); return v; };
	auto S = [&]() { int n = I(); std::string s(n, 0); fread(&s[0], 1, n, h); return s; };
	int nb = I(); for (int i = 0; i < nb; ++i) m.bones.push_back(S());
	int np = I(); for (int i = 0; i < np; ++i) m.parts.push_back(S());
	m.nv = I(); m.nt = I(); m.P.resize(m.nv); m.N.resize(m.nv); m.bi.resize(m.nv * 8); m.bw.resize(m.nv * 8); m.sid.resize(m.nv); m.part.resize(m.nv); m.fin.resize(m.nv); m.T.resize(m.nt * 3); m.mat.resize(m.nt);
	fread(m.P.data(), 12, m.nv, h); fread(m.N.data(), 12, m.nv, h); fread(m.bi.data(), 4, m.nv * 8, h); fread(m.bw.data(), 4, m.nv * 8, h);
	fread(m.sid.data(), 4, m.nv, h); fread(m.part.data(), 4, m.nv, h); fread(m.fin.data(), 4, m.nv, h); fread(m.T.data(), 4, m.nt * 3, h); size_t r = fread(m.mat.data(), 4, m.nt, h); fclose(h); return r == (size_t)m.nt;
}
struct Pose { std::string clip; std::vector<float> M; };
static void loadPoses(const char* f, const Mesh& m, std::vector<Pose>& out)
{
	std::ifstream in(f); std::string line; std::vector<int> map;   // file bone -> mesh bone
	while (std::getline(in, line))
	{
		std::istringstream s(line); std::string k; s >> k;
		if (k == "bones") { std::string b; while (s >> b) { int at = -1; for (int i = 0; i < (int)m.bones.size(); ++i) if (m.bones[i] == b) at = i; map.push_back(at); } }
		else if (k == "pose")
		{
			Pose p; s >> p.clip; p.M.assign(m.bones.size() * 12, 0.f);
			for (size_t b = 0; b < map.size(); ++b) { float v[12]; for (float& x : v) s >> x; if (map[b] >= 0) memcpy(&p.M[map[b] * 12], v, 48); }
			out.push_back(p);
		}
	}
}
struct Skinned { std::vector<V3> P, N, TN, TC; };
static void skin(const Mesh& m, const Pose* p, Skinned& o)
{
	o.P = m.P; o.N = m.N;
	if (p) for (int i = 0; i < m.nv; ++i)
	{
		V3 q{ 0, 0, 0 }, n{ 0, 0, 0 }; const V3 a = m.P[i], b = m.N[i];
		for (int k = 0; k < 8; ++k)
		{
			const float w = m.bw[i * 8 + k]; if (w <= 0) continue; const float* M = &p->M[m.bi[i * 8 + k] * 12];
			q = q + V3{ a.x * M[0] + a.y * M[3] + a.z * M[6] + M[9], a.x * M[1] + a.y * M[4] + a.z * M[7] + M[10], a.x * M[2] + a.y * M[5] + a.z * M[8] + M[11] } * w;
			n = n + V3{ b.x * M[0] + b.y * M[3] + b.z * M[6], b.x * M[1] + b.y * M[4] + b.z * M[7], b.x * M[2] + b.y * M[5] + b.z * M[8] } * w;
		}
		o.P[i] = q; o.N[i] = nrm(n);
	}
	o.TN.resize(m.nt); o.TC.resize(m.nt);
	for (int t = 0; t < m.nt; ++t)
	{
		const V3 a = o.P[m.T[t * 3]], b = o.P[m.T[t * 3 + 1]], c = o.P[m.T[t * 3 + 2]];
		o.TN[t] = nrm(cross(c - a, b - a)); o.TC[t] = (a + b + c) * (1 / 3.f);   // engine winding: (b-a)x(c-a) points inwards
	}
}
struct Bvh
{
	struct Node { V3 lo, hi; int a, n; };   // n > 0: leaf [a, a+n), else children a, a+1
	std::vector<Node> nd; std::vector<int> id; const Mesh* m; const Skinned* s;
	void build(const Mesh& mm, const Skinned& ss, const std::vector<char>& skip)
	{
		m = &mm; s = &ss; id.clear(); nd.clear(); for (int t = 0; t < mm.nt; ++t) if (!skip[t]) id.push_back(t);
		nd.reserve(id.size()); nd.push_back({}); split(0, 0, (int)id.size());
	}
	void split(int k, int a, int n)
	{
		V3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f }, cl = lo, ch = hi;
		for (int i = a; i < a + n; ++i)
		{
			for (int j = 0; j < 3; ++j) { const V3 p = s->P[m->T[id[i] * 3 + j]]; lo = { std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z) }; hi = { std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z) }; }
			const V3 c = s->TC[id[i]]; cl = { std::min(cl.x, c.x), std::min(cl.y, c.y), std::min(cl.z, c.z) }; ch = { std::max(ch.x, c.x), std::max(ch.y, c.y), std::max(ch.z, c.z) };
		}
		nd[k].lo = lo; nd[k].hi = hi;
		if (n <= 6) { nd[k].a = a; nd[k].n = n; return; }
		const V3 e = ch - cl; const int x = e.x > e.y ? (e.x > e.z ? 0 : 2) : (e.y > e.z ? 1 : 2);
		const int h = n / 2; std::nth_element(id.begin() + a, id.begin() + a + h, id.begin() + a + n, [&](int p, int q) { return ax(s->TC[p], x) < ax(s->TC[q], x); });
		const int c = (int)nd.size(); nd.push_back({}); nd.push_back({}); nd[k].a = c; nd[k].n = 0; split(c, a, h); split(c + 1, a + h, n - h);
	}
	/** calls f(tri, t) for every hit with t in (t0, t1); f returns true to stop */
	template<class F> bool ray(V3 o, V3 d, float t0, float t1, F f) const
	{
		const V3 inv{ 1 / (fabsf(d.x) > 1e-9f ? d.x : 1e-9f), 1 / (fabsf(d.y) > 1e-9f ? d.y : 1e-9f), 1 / (fabsf(d.z) > 1e-9f ? d.z : 1e-9f) };
		int st[64], sp = 0; st[sp++] = 0;
		while (sp)
		{
			const Node& k = nd[st[--sp]];
			const float ax_ = (k.lo.x - o.x) * inv.x, bx = (k.hi.x - o.x) * inv.x, ay = (k.lo.y - o.y) * inv.y, by = (k.hi.y - o.y) * inv.y, az = (k.lo.z - o.z) * inv.z, bz = (k.hi.z - o.z) * inv.z;
			const float n = std::max(std::max(std::min(ax_, bx), std::min(ay, by)), std::max(std::min(az, bz), t0)), x = std::min(std::min(std::max(ax_, bx), std::max(ay, by)), std::min(std::max(az, bz), t1));
			if (n > x) continue;
			if (k.n == 0) { st[sp++] = k.a; st[sp++] = k.a + 1; continue; }
			for (int i = k.a; i < k.a + k.n; ++i)
			{
				const int t = id[i]; const V3 a = s->P[m->T[t * 3]], e1 = s->P[m->T[t * 3 + 1]] - a, e2 = s->P[m->T[t * 3 + 2]] - a, h = cross(d, e2); const float det = dot(e1, h);
				if (fabsf(det) < 1e-9f) continue; const float iv = 1 / det; const V3 q = o - a; const float u = dot(q, h) * iv; if (u < 0 || u > 1) continue;
				const V3 r = cross(q, e1); const float v = dot(d, r) * iv; if (v < 0 || u + v > 1) continue; const float w = dot(e2, r) * iv;
				if (w > t0 && w < t1 && f(t, w)) return true;
			}
		}
		return false;
	}
};
static std::vector<V3> hemi;
static V3 around(V3 n, V3 l) { const V3 u = nrm(cross(fabsf(n.z) < 0.9f ? V3{ 0, 0, 1 } : V3{ 1, 0, 0 }, n)), v = cross(n, u); return u * l.x + v * l.y + n * l.z; }

int main(int argc, char** argv)
{
	if (argc < 5) return 2;
	const std::string mode = argv[1]; Mesh m; if (!load(argv[2], m)) { printf("no mesh\n"); return 1; }
	std::vector<Pose> poses; loadPoses(argv[3], m, poses);
	if (mode == "render")
	{
		const std::string clip = argv[5]; const int idx = atoi(argv[6]); const float yaw = (float)atof(argv[7]) * 0.0174533f; const int W = atoi(argv[8]), H = atoi(argv[9]); const float R = (float)atof(argv[10]), cx = (float)atof(argv[11]), cz = (float)atof(argv[12]);
		const Pose* p = nullptr; int k = 0; for (auto& q : poses) if (q.clip == clip && k++ == idx) p = &q;
		Skinned s; skin(m, p, s); const float c = cosf(yaw), sn = sinf(yaw);
		std::vector<float> Z(W * H, -1e9f); std::vector<unsigned char> I(W * H * 3); for (int i = 0; i < W * H; ++i) { I[i * 3] = 150; I[i * 3 + 1] = 150; I[i * 3 + 2] = 146; }
		const V3 L = nrm({ 0.45f, 0.75f, 0.6f }), L2 = nrm({ -0.8f, 0.2f, 0.1f });
		for (int t = 0; t < m.nt; ++t)
		{
			V3 q[3], n[3]; for (int j = 0; j < 3; ++j) { const int v = m.T[t * 3 + j]; const V3 a = s.P[v], b = s.N[v]; q[j] = { W * 0.5f - ((a.x * c - a.y * sn) - cx) / R, H * 0.5f - (a.z - cz) / R, a.x * sn + a.y * c }; n[j] = { a.x * 0 + (b.x * c - b.y * sn), b.x * sn + b.y * c, b.z }; }
			const float ar = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x); const V3 tn = s.TN[t]; if (fabsf(ar) < 1e-7f || tn.x * sn + tn.y * c <= 0) continue;
			const float f = m.fin[m.T[t * 3]]; const int mt = m.mat[t]; float col[3] = { 70, 76, 130 };
			auto C = [&](float r, float g, float b) { col[0] = r; col[1] = g; col[2] = b; };
			if (mt == 0) C(200, 60, 40); else if (mt == 2) C(70, 235, 245); else if (mt == 3) C(200, 255, 255); else if (f < .19f) C(120, 84, 72); else if (f < .4f) C(150, 160, 190); else if (f < .59f) C(84, 92, 160); else if (f < .76f) C(130, 118, 176); else if (f < .92f) C(220, 170, 90); else C(255, 200, 110);
			const int x0 = std::max(0, (int)floorf(std::min({ q[0].x, q[1].x, q[2].x }))), x1 = std::min(W - 1, (int)ceilf(std::max({ q[0].x, q[1].x, q[2].x }))), y0 = std::max(0, (int)floorf(std::min({ q[0].y, q[1].y, q[2].y }))), y1 = std::min(H - 1, (int)ceilf(std::max({ q[0].y, q[1].y, q[2].y })));
			for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x)
			{
				const float px = x + .5f, py = y + .5f, w1 = ((px - q[0].x) * (q[2].y - q[0].y) - (py - q[0].y) * (q[2].x - q[0].x)) / ar, w2 = ((q[1].x - q[0].x) * (py - q[0].y) - (q[1].y - q[0].y) * (px - q[0].x)) / ar, w0 = 1 - w1 - w2; if (w0 < 0 || w1 < 0 || w2 < 0) continue;
				const float z = q[0].z * w0 + q[1].z * w1 + q[2].z * w2; float& b = Z[y * W + x]; if (z <= b) continue; b = z;
				const V3 nn = nrm(n[0] * w0 + n[1] * w1 + n[2] * w2); const V3 lv{ -nn.x, nn.y, nn.z }; const float l = 0.30f + 0.62f * std::max(0.f, dot(lv, L)) + 0.2f * std::max(0.f, dot(lv, L2));
				for (int j = 0; j < 3; ++j) I[(y * W + x) * 3 + j] = (unsigned char)std::min(255.f, col[j] * (mt >= 2 ? .75f + .25f * l : l * 1.1f));
			}
		}
		FILE* h = fopen(argv[4], "wb"); fwrite(I.data(), 1, I.size(), h); fclose(h); return 0;
	}
	const bool bCull = argc > 5 && atoi(argv[5]) != 0;
	hemi.push_back({ 0, 0, 1 }); for (int k = 0; k < 6; ++k) { const float a = k * 1.0472f; hemi.push_back({ sinf(.75f) * cosf(a), sinf(.75f) * sinf(a), cosf(.75f) }); hemi.push_back({ sinf(1.25f) * cosf(a + .5f), sinf(1.25f) * sinf(a + .5f), cosf(1.25f) }); }
	std::vector<char> none(m.nt, 0);
	// what covers what in the bind pose
	Skinned B; skin(m, nullptr, B); Bvh bb; bb.build(m, B, none);
	std::vector<std::vector<int>> cover(m.nt); std::vector<char> open(m.nv, 0);
	auto free_ = [&](const Bvh& b, V3 o, V3 d, float len) { return !b.ray(o, d, 0.02f, len, [&](int t, float) { return dot(b.s->TN[t], d) > 0; }); };
	for (int t = 0; t < m.nt; ++t)
		for (int k : { 0, 1, 3, 5, 7, 9, 11 }) { const V3 d = around(B.TN[t], hemi[k]); bb.ray(B.TC[t], d, 0.0f, 9.f, [&](int o, float) { if (dot(B.TN[o], d) > 0 && m.sid[m.T[o * 3]] != m.sid[m.T[t * 3]]) { const int s = m.sid[m.T[o * 3]]; auto& c = cover[t]; if (std::find(c.begin(), c.end(), s) == c.end()) c.push_back(s); } return false; }); }
	for (int v = 0; v < m.nv; ++v) open[v] = free_(bb, B.P[v] + B.N[v] * 0.03f, B.N[v], 60.f);
	auto covers = [&](int t, int s) { const auto& c = cover[t]; return std::find(c.begin(), c.end(), s) != c.end(); };
	const int NT = 3;
	auto each = [&](auto fn) { std::atomic<int> at{ 0 }; std::vector<std::thread> th; for (int k = 0; k < NT; ++k) th.emplace_back([&] { for (;;) { const int i = at++; if (i >= (int)poses.size()) break; fn(i); } }); for (auto& t : th) t.join(); };
	std::vector<char> cull(m.nt, 0);
	if (bCull)
	{
		std::vector<char> legit(m.nt, 0), poke(m.nt, 0);
		auto see = [&](const Skinned& s, const Bvh& b, int seed)
		{
			for (int t = 0; t < m.nt; ++t)
			{
				if (legit[t]) continue;
				for (int smp = 0; smp < 4 && !legit[t]; ++smp) for (const V3& h : hemi)
				{
					const float ra = (seed * 13 + t * 7 + smp * 3) * 0.37f, ca = cosf(ra), sa = sinf(ra); const V3 d = around(s.TN[t], { h.x * ca - h.y * sa, h.x * sa + h.y * ca, h.z }), o = (smp ? s.TC[t] * 0.12f + s.P[m.T[t * 3 + smp - 1]] * 0.88f : s.TC[t]) + s.TN[t] * 0.03f; if (!free_(b, o, d, 60.f)) continue;
					const bool out = !cover[t].empty() && b.ray(o, d * -1.f, 0.0f, 5.f, [&](int x, float) { return dot(s.TN[x], d) > 0 && covers(t, m.sid[m.T[x * 3]]); });
					if (!out) { legit[t] = 1; break; } poke[t] = 1;
				}
			}
		};
		see(B, bb, 0); each([&](int i) { Skinned s; skin(m, &poses[i], s); Bvh b; b.build(m, s, none); see(s, b, i + 1); });
		// neighbours of what shows stay as well (poses between the tested ones), unless they are known to come through
		std::map<std::array<int, 3>, char> pt; auto key = [&](int v) { const V3 p = m.P[v]; return std::array<int, 3>{ (int)lroundf(p.x * 50), (int)lroundf(p.y * 50), (int)lroundf(p.z * 50) }; };
		for (int t = 0; t < m.nt; ++t) if (legit[t]) for (int j = 0; j < 3; ++j) pt[key(m.T[t * 3 + j])] = 1;
		for (int t = 0; t < m.nt; ++t) { bool ring = false; for (int j = 0; j < 3; ++j) ring |= pt.count(key(m.T[t * 3 + j])) > 0; if (m.parts[m.part[m.T[t * 3]]] == "koszula") continue; cull[t] = !legit[t] && !(ring && !poke[t]); }
	}
	struct Cell { int n = 0, bad = 0; double sum = 0; float mx = 0; };
	std::vector<std::map<std::pair<int, int>, Cell>> per(poses.size());   // (covered part, what comes through)
	std::vector<std::map<int, int>> total(poses.size());
	std::vector<char> used(m.nv, 0); for (int t = 0; t < m.nt; ++t) if (!cull[t]) for (int j = 0; j < 3; ++j) used[m.T[t * 3 + j]] = 1;
	each([&](int i)
	{
		Skinned s; skin(m, &poses[i], s); Bvh b; b.build(m, s, cull);
		for (int v = 0; v < m.nv; ++v)
		{
			if (!open[v] || !used[v] || m.part[v] == 0) continue; ++total[i][m.part[v]];
			const V3 d = s.N[v], o = s.P[v]; float best = 1e9f; int bt = -1;
			b.ray(o, d, 0.05f, 4.f, [&](int t, float w) { if (w < best && dot(s.TN[t], d) > 0.2f && covers(t, m.sid[v])) { best = w; bt = t; } return false; });
			if (bt < 0) continue; const V3 q = o + d * (best + 0.03f);
			bool vis = false; for (int k : { 0, 1, 5, 9 }) vis |= free_(b, q, around(s.TN[bt], hemi[k]), 60.f); if (!vis) continue;
			Cell& c = per[i][{ m.part[v], m.part[m.T[bt * 3]] }]; ++c.bad; c.sum += best; c.mx = std::max(c.mx, best);
		}
	});
	FILE* h = fopen(argv[4], "w");
	for (size_t i = 0; i < poses.size(); ++i)
	{
		for (auto& t : total[i]) fprintf(h, "total\t%s\t%d\t%s\t%d\n", poses[i].clip.c_str(), (int)i, m.parts[t.first].c_str(), t.second);
		for (auto& c : per[i]) fprintf(h, "bad\t%s\t%d\t%s\t%s\t%d\t%.2f\t%.2f\n", poses[i].clip.c_str(), (int)i, m.parts[c.first.first].c_str(), m.parts[c.first.second].c_str(), c.second.bad, c.second.sum / c.second.bad, c.second.mx);
	}
	if (bCull) { fprintf(h, "cull"); for (int t = 0; t < m.nt; ++t) if (cull[t]) fprintf(h, " %d", t); fprintf(h, "\n"); }
	fclose(h); return 0;
}
