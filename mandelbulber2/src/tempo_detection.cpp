/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-17 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
 *                                        ,=mm=§M ]=4 yJKA"/-Nsaj  "Bw,==,,
 * This file is part of Mandelbulber.    §R.r= jw",M  Km .mM  FW ",§=ß., ,TN
 *                                     ,4R =%["w[N=7]J '"5=],""]]M,w,-; T=]M
 * Mandelbulber is free software:     §R.ß~-Q/M=,=5"v"]=Qf,'§"M= =,M.§ Rz]M"Kw
 * you can redistribute it and/or     §w "xDY.J ' -"m=====WeC=\ ""%""y=%"]"" §
 * modify it under the terms of the    "§M=M =D=4"N #"%==A%p M§ M6  R' #"=~.4M
 * GNU General Public License as        §W =, ][T"]C  §  § '§ e===~ U  !§[Z ]N
 * published by the                    4M",,Jm=,"=e~  §  §  j]]""N  BmM"py=ßM
 * Free Software Foundation,          ]§ T,M=& 'YmMMpM9MMM%=w=,,=MT]M m§;'§,
 * either version 3 of the License,    TWw [.j"5=~N[=§%=%W,T ]R,"=="Y[LFT ]N
 * or (at your option)                   TW=,-#"%=;[  =Q:["V""  ],,M.m == ]N
 * any later version.                      J§"mr"] ,=,," =="""J]= M"M"]==ß"
 *                                          §= "=C=4 §"eM "=B:m|4"]#F,§~
 * Mandelbulber is distributed in            "9w=,,]w em%wJ '"~" ,=,,ß"
 * the hope that it will be useful,                 . "K=  ,=RMMMßM"""
 * but WITHOUT ANY WARRANTY;                            .'''
 * without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 * You should have received a copy of the GNU General Public License
 * along with Mandelbulber. If not, see <http://www.gnu.org/licenses/>.
 *
 * ###########################################################################
 *
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * Detection of the tempo (beats per minute) of an audio track
 */

#include "tempo_detection.h"

#include <algorithm>
#include <cmath>

#include <QtGlobal>

#include <gsl/gsl_fft_complex.h>

namespace
{
const double envelopeRate = 200.0; // values of the envelope per second
const double bassFrequency = 200.0;
const double minBpm = 60.0;
const double maxBpm = 200.0;

// Keeps only the peaks above the local average (one second) and scales the average to 1
std::vector<double> NormalizedOnsets(const std::vector<double> &flux)
{
	const int length = int(flux.size());
	std::vector<double> sum(length + 1, 0.0);
	for (int i = 0; i < length; i++)
	{
		sum[i + 1] = sum[i] + flux[i];
	}
	const int half = int(envelopeRate / 2);
	std::vector<double> onsets(length);
	double total = 0.0;
	for (int i = 0; i < length; i++)
	{
		const int first = std::max(i - half, 0);
		const int last = std::min(i + half, length);
		onsets[i] = std::max(flux[i] - (sum[last] - sum[first]) / (last - first), 0.0);
		total += onsets[i];
	}
	if (total > 0.0)
	{
		for (double &onset : onsets)
		{
			onset *= length / total;
		}
	}
	return onsets;
}

// Strength of the note onsets over the time: sum of all increases in the logarithmic spectrum
std::vector<double> OnsetEnvelope(const std::vector<float> &samples, int sampleRate)
{
	// window of about 23 ms (1024 samples at 44.1 kHz)
	int windowSize = 256;
	while (windowSize < sampleRate / 50)
	{
		windowSize *= 2;
	}

	const int length = int(samples.size() * envelopeRate / sampleRate);
	const int bins = windowSize / 2;
	const int bassBins = std::max(int(bassFrequency * windowSize / sampleRate), 2);
	std::vector<std::vector<float>> spectrum(length);

#pragma omp parallel for
	for (int i = 0; i < length; i++)
	{
		// an onset gives the highest increase when it fills the last quarter of the window
		const qint64 start = qint64(i * double(sampleRate) / envelopeRate) - windowSize * 3 / 4;
		std::vector<double> data(windowSize * 2, 0.0);
		for (int j = 0; j < windowSize; j++)
		{
			const qint64 index = start + j;
			if (index < 0 || index >= qint64(samples.size())) continue;
			data[2 * j] = samples[index] * 0.5 * (1.0 - cos(2.0 * M_PI * j / (windowSize - 1)));
		}
		gsl_fft_complex_radix2_forward(data.data(), 1, windowSize);
		spectrum[i].resize(bins);
		for (int j = 0; j < bins; j++)
		{
			const double magnitude = sqrt(data[2 * j] * data[2 * j] + data[2 * j + 1] * data[2 * j + 1]);
			spectrum[i][j] = float(log1p(10.0 * magnitude));
		}
	}

	std::vector<double> flux(length, 0.0);
	std::vector<double> bassFlux(length, 0.0);
	for (int i = 1; i < length; i++)
	{
		for (int j = 0; j < bins; j++)
		{
			const double increase = std::max(spectrum[i][j] - spectrum[i - 1][j], 0.0f);
			flux[i] += increase;
			if (j < bassBins) bassFlux[i] += increase;
		}
	}

	// The bass is weighted more, because the beat is mostly marked by the bass drum, while a hi-hat
	// between the beats covers many more frequencies.
	std::vector<double> envelope = NormalizedOnsets(flux);
	const std::vector<double> bass = NormalizedOnsets(bassFlux);
	for (int i = 0; i < length; i++)
	{
		envelope[i] += 2.0 * bass[i];
	}
	return envelope;
}

// interpolated value of the envelope
double EnvelopeAt(const std::vector<double> &envelope, double position)
{
	const qint64 index = qint64(floor(position));
	if (index < 0 || index + 1 >= qint64(envelope.size())) return 0.0;
	const double fraction = position - index;
	return envelope[index] * (1.0 - fraction) + envelope[index + 1] * fraction;
}

// average envelope at the beats, for a period and an offset given in envelope values
double BeatScore(const std::vector<double> &envelope, double period, double offset)
{
	double sum = 0.0;
	int count = 0;
	for (double position = offset; position < envelope.size(); position += period)
	{
		sum += EnvelopeAt(envelope, position);
		count++;
	}
	return count > 0 ? sum / count : 0.0;
}

// strength of the periodicity: amplitude of the first two harmonics
double PeriodScore(const std::vector<double> &envelope, double period)
{
	double score = 0.0;
	for (int harmonic = 1; harmonic <= 2; harmonic++)
	{
		double re = 0.0;
		double im = 0.0;
		const double omega = 2.0 * M_PI * harmonic / period;
		for (size_t i = 0; i < envelope.size(); i++)
		{
			if (envelope[i] == 0.0) continue;
			re += envelope[i] * cos(omega * i);
			im += envelope[i] * sin(omega * i);
		}
		score += sqrt(re * re + im * im);
	}
	return score;
}
} // namespace

sTempo DetectTempo(const std::vector<float> &samples, int sampleRate)
{
	sTempo tempo;
	if (sampleRate <= 0) return tempo;

	const std::vector<double> envelope = OnsetEnvelope(samples, sampleRate);
	const double minPeriod = 60.0 * envelopeRate / maxBpm;
	const double maxPeriod = 60.0 * envelopeRate / minBpm;
	const int length = int(envelope.size());

	// at least four of the longest beats are needed
	if (length < 4 * maxPeriod) return tempo;
	if (*std::max_element(envelope.begin(), envelope.end()) <= 0.0) return tempo;

	// rough period: autocorrelation of the envelope, which also has to fit to two and four beats.
	// Of several possible multiples the one closer to 120 beats per minute is preferred.
	const int maxLag = std::min(int(maxPeriod * 4) + 2, length - 1);
	std::vector<double> correlation(maxLag + 1, 0.0);
#pragma omp parallel for
	for (int lag = 1; lag <= maxLag; lag++)
	{
		double sum = 0.0;
		for (int i = 0; i + lag < length; i++)
			sum += envelope[i] * envelope[i + lag];
		correlation[lag] = sum / (length - lag);
	}

	double bestScore = 0.0;
	double period = 0.0;
	for (double p = minPeriod; p <= maxPeriod; p += 0.25)
	{
		const double octaves = log2(p / (60.0 * envelopeRate / 120.0));
		const double score = (EnvelopeAt(correlation, p) + 0.5 * EnvelopeAt(correlation, 2.0 * p)
													 + 0.25 * EnvelopeAt(correlation, 4.0 * p))
												 * exp(-0.5 * octaves * octaves);
		if (score > bestScore)
		{
			bestScore = score;
			period = p;
		}
	}
	if (period <= 0.0) return tempo;

	// exact period: a small error adds up over the whole track, so the step of the frequency is a
	// fraction of the frequency resolution of the track
	const double frequency = 1.0 / period;
	const double step = 0.1 / length;
	const int steps = std::max(int(frequency * 0.02 / step), 5);
	std::vector<double> scores(2 * steps + 1);
#pragma omp parallel for
	for (int i = 0; i < 2 * steps + 1; i++)
	{
		scores[i] = PeriodScore(envelope, 1.0 / (frequency + (i - steps) * step));
	}
	const int best = int(std::max_element(scores.begin(), scores.end()) - scores.begin());
	double peak = best;
	if (best > 0 && best < 2 * steps)
	{
		// top of the parabola through the highest value and its neighbors
		const double curvature = scores[best - 1] - 2.0 * scores[best] + scores[best + 1];
		if (curvature < 0.0) peak += 0.5 * (scores[best - 1] - scores[best + 1]) / curvature;
	}
	period = 1.0 / (frequency + (peak - steps) * step);

	// time of the first beat
	double bestOffset = 0.0;
	bestScore = 0.0;
	for (double offset = 0.0; offset < period; offset += 0.25)
	{
		const double score = BeatScore(envelope, period, offset);
		if (score > bestScore)
		{
			bestScore = score;
			bestOffset = offset;
		}
	}

	tempo.bpm = 60.0 * envelopeRate / period;
	tempo.firstBeat = bestOffset / envelopeRate;
	return tempo;
}
