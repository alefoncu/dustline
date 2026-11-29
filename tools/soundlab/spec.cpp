// Espectrograma de un WAV mono de 16 bits a PPM (frecuencia en escala logarítmica 40 Hz-12 kHz, tiempo a lo ancho)
#include <cstdio>
#include <cmath>
#include <complex>
#include <vector>
#include <algorithm>
#include <cstdint>
static void Fft(std::vector<std::complex<float>>& A)
{
	const size_t N = A.size();
	for (size_t i = 1, j = 0; i < N; ++i) { size_t b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(A[i], A[j]); }
	for (size_t L = 2; L <= N; L <<= 1) { const float Ang = -2.f * 3.14159265f / (float)L; const std::complex<float> W(std::cos(Ang), std::sin(Ang));
		for (size_t i = 0; i < N; i += L) { std::complex<float> Wn(1.f, 0.f); for (size_t k = 0; k < L / 2; ++k) { const auto U = A[i + k], V = A[i + k + L / 2] * Wn; A[i + k] = U + V; A[i + k + L / 2] = U - V; Wn *= W; } } }
}
int main(int argc, char** argv)
{
	if (argc < 3) return 1;
	FILE* F = std::fopen(argv[1], "rb"); if (!F) return 1;
	std::fseek(F, 44, SEEK_SET); std::vector<int16_t> S; int16_t v; while (std::fread(&v, 2, 1, F) == 1) S.push_back(v); std::fclose(F);
	const int SR = 48000, Nf = 4096, W = 900, H = 300;
	std::vector<uint8_t> Img((size_t)W * H * 3, 0); std::vector<float> Dbs((size_t)W * H); float Mx = -200.f;
	for (int x = 0; x < W; ++x)
	{
		const size_t C = (size_t)((double)x / W * (S.size() - Nf));
		std::vector<std::complex<float>> A(Nf);
		for (int i = 0; i < Nf; ++i) { const float Hn = 0.5f - 0.5f * std::cos(2.f * 3.14159265f * i / (Nf - 1)); A[i] = S[C + i] / 32768.f * Hn; }
		Fft(A);
		for (int y = 0; y < H; ++y)
		{
			const float Fq = 40.f * std::pow(12000.f / 40.f, 1.f - (float)y / (H - 1));
			const int Bn = std::min(Nf / 2 - 1, (int)(Fq / SR * Nf));
			float Mag = 0.f; for (int k = std::max(1, Bn - 1); k <= Bn + 1; ++k) Mag = std::max(Mag, std::abs(A[k]));
			const float Db = 20.f * std::log10(Mag + 1e-9f); Dbs[(size_t)y * W + x] = Db; Mx = std::max(Mx, Db);
		}
	}
	for (size_t i = 0; i < Dbs.size(); ++i)
	{
		const float T = std::max(0.f, std::min(1.f, (Dbs[i] - Mx + 60.f) / 60.f));
		uint8_t* P = &Img[i * 3];
		P[0] = (uint8_t)(255 * std::min(1.f, T * 1.6f)); P[1] = (uint8_t)(255 * std::max(0.f, T * 1.6f - 0.6f)); P[2] = (uint8_t)(255 * std::max(0.f, std::min(1.f, T * 3.f)) * (1.f - T));
	}
	FILE* O = std::fopen(argv[2], "wb"); std::fprintf(O, "P6 %d %d 255\n", W, H); std::fwrite(Img.data(), 1, Img.size(), O); std::fclose(O);
	return 0;
}
