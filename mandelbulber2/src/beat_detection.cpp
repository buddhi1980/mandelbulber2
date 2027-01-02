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
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * Detection of the beats and bars of an audio track
 */

#include "beat_detection.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include <gsl/gsl_fft_complex.h>

namespace
{
const double pi = 3.14159265358979323846;
const double frameRate = 100.0; // analyzed frames per second

const int numberOfBands = 24;
const double lowestFrequency = 40.0;
const double highestFrequency = 10000.0;
const double bassFrequency = 160.0;

const double minBpm = 40.0;
const double maxBpm = 240.0;
const int tempiPerOctave = 48;
const double preferredBpm = 110.0;
const double tempoWindow = 8.0;			 // seconds
const double tempoStep = 0.5;				 // seconds
const double shortestBar = 1.3;			 // seconds
const double longestBar = 5.0;			 // seconds
const double lowestConfidence = 0.3; // noise gives lower values
const double latency = 0.0045; // seconds between the start of a hard sound and the detected peak

using tSeries = std::vector<double>;

int SizeOfWindow(int sampleRate, double seconds)
{
	int size = 128;
	while (size < sampleRate * seconds)
		size *= 2;
	return size;
}

// Power spectrum of a part of the track. Samples outside of the track are silent.
void PowerSpectrum(const std::vector<float> &samples, std::int64_t start, const tSeries &window,
	tSeries &data, tSeries &power)
{
	const int size = int(window.size());
	const std::int64_t length = std::int64_t(samples.size());
	data.assign(size * 2, 0.0);
	for (int i = 0; i < size; i++)
	{
		const std::int64_t index = start + i;
		if (index >= 0 && index < length) data[2 * i] = samples[index] * window[i];
	}
	gsl_fft_complex_radix2_forward(data.data(), 1, size);
	power.resize(size / 2);
	for (int i = 0; i < size / 2; i++)
	{
		power[i] = data[2 * i] * data[2 * i] + data[2 * i + 1] * data[2 * i + 1];
	}
}

tSeries HannWindow(int size)
{
	tSeries window(size);
	for (int i = 0; i < size; i++)
	{
		window[i] = 0.5 - 0.5 * cos(2.0 * pi * i / (size - 1));
	}
	return window;
}

// average of the values around every position
tSeries LocalMean(const tSeries &values, int halfWidth)
{
	const int length = int(values.size());
	tSeries sum(length + 1, 0.0);
	for (int i = 0; i < length; i++)
	{
		sum[i + 1] = sum[i] + values[i];
	}
	tSeries mean(length);
	for (int i = 0; i < length; i++)
	{
		const int first = std::max(i - halfWidth, 0);
		const int last = std::min(i + halfWidth + 1, length);
		mean[i] = (sum[last] - sum[first]) / (last - first);
	}
	return mean;
}

// Keeps what is above the local average and scales it to the local deviation, so quiet passages
// count as much as loud ones
tSeries Normalize(const tSeries &values)
{
	const int length = int(values.size());
	tSeries result(length);
	const tSeries mean = LocalMean(values, int(0.5 * frameRate));
	for (int i = 0; i < length; i++)
	{
		result[i] = std::max(values[i] - mean[i], 0.0);
	}
	tSeries squares(length);
	double total = 0.0;
	for (int i = 0; i < length; i++)
	{
		squares[i] = result[i] * result[i];
		total += squares[i];
	}
	const tSeries deviation = LocalMean(squares, int(4.0 * frameRate));
	const double floor = 0.01 * total / std::max(length, 1);
	for (int i = 0; i < length; i++)
	{
		const double scale = sqrt(deviation[i] + floor);
		if (scale > 0.0) result[i] /= scale;
	}
	return result;
}

struct sOnsets
{
	tSeries all;			// strength of the onsets in all bands
	tSeries bass;			// strength of the onsets in the bass
	tSeries loudness; // power of the sound
};

// Strength of the onsets of notes: increase of the logarithmic power in bands of growing width.
// Every band is related to its own level in the seconds around it, and the increase is measured
// against the highest of the neighboring bands, so a vibrato doesn't count as an onset.
sOnsets DetectOnsets(const std::vector<float> &samples, int sampleRate, double windowLength)
{
	const int length = int(samples.size() * frameRate / sampleRate);
	const tSeries window = HannWindow(SizeOfWindow(sampleRate, windowLength));
	const int size = int(window.size());
	const double binWidth = double(sampleRate) / size;

	std::vector<int> edges;
	const double highest = std::min(highestFrequency, sampleRate / 2.0);
	int previous = 1;
	for (int band = 1; band <= numberOfBands; band++)
	{
		const double frequency =
			lowestFrequency * pow(highest / lowestFrequency, double(band) / numberOfBands);
		const int edge = std::min(std::max(previous + 1, int(frequency / binWidth)), size / 2);
		if (edges.empty()) edges.push_back(previous);
		if (edge > previous) edges.push_back(edge);
		previous = edge;
	}
	const int bands = int(edges.size()) - 1;

	std::vector<std::vector<float>> levels(length);
	sOnsets onsets;
	onsets.loudness.resize(length);
#pragma omp parallel for
	for (int i = 0; i < length; i++)
	{
		tSeries data;
		tSeries power;
		// an onset gives the highest increase when it is in the last third of the window
		const std::int64_t start =
			std::int64_t(std::int64_t(i) * sampleRate / frameRate) - size * 2 / 3;
		PowerSpectrum(samples, start, window, data, power);
		levels[i].resize(bands);
		double total = 0.0;
		for (int band = 0; band < bands; band++)
		{
			double sum = 0.0;
			for (int bin = edges[band]; bin < edges[band + 1]; bin++)
			{
				sum += power[bin];
			}
			levels[i][band] = float(sum);
			total += sum;
		}
		onsets.loudness[i] = total;
	}

	float maximum = 0.0f;
	for (const std::vector<float> &level : levels)
	{
		for (float value : level)
		{
			maximum = std::max(maximum, value);
		}
	}
	if (maximum <= 0.0f)
	{
		onsets.all.assign(length, 0.0);
		onsets.bass = onsets.all;
		return onsets;
	}

	// highest level of every band in blocks of one second, looking three seconds around
	const int block = int(frameRate);
	const int blocks = length / block + 1;
	std::vector<std::vector<float>> peaks(blocks, std::vector<float>(bands, maximum * 1e-6f));
	for (int i = 0; i < length; i++)
	{
		for (int near = std::max(i / block - 3, 0); near <= std::min(i / block + 3, blocks - 1); near++)
		{
			for (int band = 0; band < bands; band++)
			{
				peaks[near][band] = std::max(peaks[near][band], levels[i][band]);
			}
		}
	}
	for (int i = 0; i < length; i++)
	{
		for (int band = 0; band < bands; band++)
		{
			levels[i][band] = std::log1p(1000.0f * levels[i][band] / peaks[i / block][band]);
		}
	}

	const int lag = std::max(int(windowLength * 0.5 * frameRate), 1);
	tSeries increase(length, 0.0);
	tSeries bassIncrease(length, 0.0);
	for (int i = lag; i < length; i++)
	{
		for (int band = 0; band < bands; band++)
		{
			const std::vector<float> &before = levels[i - lag];
			float highestBefore = before[band];
			if (band > 0) highestBefore = std::max(highestBefore, before[band - 1]);
			if (band + 1 < bands) highestBefore = std::max(highestBefore, before[band + 1]);
			const double value = std::max(levels[i][band] - highestBefore, 0.0f);
			increase[i] += value;
			if (edges[band] * binWidth < bassFrequency)
				bassIncrease[i] += std::max(levels[i][band] - before[band], 0.0f);
		}
	}
	onsets.all = Normalize(increase);
	onsets.bass = Normalize(bassIncrease);
	return onsets;
}

double PeriodOfState(int state)
{
	return 60.0 * frameRate / (minBpm * pow(2.0, double(state) / tempiPerOctave));
}

double ValueAt(const tSeries &values, double position)
{
	const int index = int(floor(position));
	if (index < 0 || index + 1 >= int(values.size())) return 0.0;
	const double fraction = position - index;
	return values[index] * (1.0 - fraction) + values[index + 1] * fraction;
}

double HighestAround(const tSeries &values, double position, int range)
{
	const int center = int(position + 0.5);
	double highest = 0.0;
	for (int i = std::max(center - range, 0); i <= std::min(center + range, int(values.size()) - 1);
		i++)
	{
		highest = std::max(highest, values[i]);
	}
	return highest;
}

// The strongest repetition within the length of a bar has to be a whole number of beats. Otherwise
// a syncopated rhythm, for example with an accent at every third sixteenth note, gives a period
// which doesn't fit into the bars. The result is how much weaker the best multiple is.
double MissingBars(const tSeries &correlation, double period)
{
	const int shortest = int(shortestBar * frameRate);
	const int longest = std::min(int(longestBar * frameRate), int(correlation.size()) - 3);
	if (longest <= shortest) return 0.0;
	const double strongest =
		*std::max_element(correlation.begin() + shortest, correlation.begin() + longest + 1);
	double ofBeats = 0.0;
	for (int beats : {2, 3, 4, 6, 8})
	{
		const double lag = beats * period;
		if (lag >= shortest - 2 && lag <= longest + 2)
			ofBeats = std::max(ofBeats, HighestAround(correlation, lag, 2));
	}
	return std::max(strongest - ofBeats, 0.0);
}

struct sTempoCurve
{
	tSeries period;	 // frames per beat, one value for every step of the tempo window
	double strength; // 0 - no periodicity, 1 - the onsets repeat exactly
};

// Period of the beats over the time. Every window gives a score for all tempi, and the path with
// the best sum is taken, in which every change of the tempo has a price.
sTempoCurve FollowTempo(const tSeries &onsets)
{
	const int length = int(onsets.size());
	const int states = int(log2(maxBpm / minBpm) * tempiPerOctave) + 1;
	const int halfWindow = int(tempoWindow * frameRate / 2.0);
	const int step = int(tempoStep * frameRate);
	const int steps = length / step + 1;
	const int maxLag = int(PeriodOfState(0) * 4.0) + 2;

	// Short smoothing, so beats which aren't exactly in time are still correlated. The square root
	// makes the accents of the bars weaker, otherwise bars are taken for beats.
	tSeries smooth(length);
	for (int i = 0; i < length; i++)
	{
		const double weights[4] = {0.4, 0.2, 0.08, 0.02};
		for (int j = -3; j <= 3; j++)
		{
			if (i + j >= 0 && i + j < length) smooth[i] += weights[std::abs(j)] * sqrt(onsets[i + j]);
		}
	}

	std::vector<tSeries> scores(steps, tSeries(states, 0.0));
	std::vector<tSeries> strengths(steps, tSeries(states, 0.0));
#pragma omp parallel for
	for (int s = 0; s < steps; s++)
	{
		// at the ends of the track the window is moved, not shortened
		int first = std::max(std::min(s * step - halfWindow, length - 2 * halfWindow), 0);
		const int size = std::min(2 * halfWindow, length - first);
		tSeries part(smooth.begin() + first, smooth.begin() + first + size);
		double mean = 0.0;
		for (double value : part)
			mean += value / size;
		double energy = 0.0;
		for (double &value : part)
		{
			value -= mean;
			energy += value * value;
		}
		if (energy <= 1e-9) continue;
		tSeries correlation(maxLag + 1, 0.0);
		for (int lag = 1; lag <= std::min(maxLag, size - int(frameRate)); lag++)
		{
			double sum = 0.0;
			for (int i = 0; i + lag < size; i++)
				sum += part[i] * part[i + lag];
			correlation[lag] = sum / energy * size / (size - lag);
		}
		for (int state = 0; state < states; state++)
		{
			const double period = PeriodOfState(state);
			const double strength =
				(ValueAt(correlation, period) + 0.5 * ValueAt(correlation, 2.0 * period)
					+ 0.25 * ValueAt(correlation, 3.0 * period) + 0.25 * ValueAt(correlation, 4.0 * period))
				/ 2.0;
			const double octaves = log2(60.0 * frameRate / period / preferredBpm);
			strengths[s][state] = strength;
			scores[s][state] =
				(strength - MissingBars(correlation, period)) * exp(-0.5 * octaves * octaves);
		}
	}

	const double priceOfOctave = 8.0;
	std::vector<std::vector<int>> from(steps, std::vector<int>(states, 0));
	tSeries best = scores[0];
	for (int s = 1; s < steps; s++)
	{
		tSeries next(states);
		for (int state = 0; state < states; state++)
		{
			double highest = -1e30;
			for (int before = 0; before < states; before++)
			{
				const double score =
					best[before] - priceOfOctave * std::abs(state - before) / double(tempiPerOctave);
				if (score > highest)
				{
					highest = score;
					from[s][state] = before;
				}
			}
			next[state] = highest + scores[s][state];
		}
		best = next;
	}

	sTempoCurve curve;
	curve.period.resize(steps);
	curve.strength = 0.0;
	int state = int(std::max_element(best.begin(), best.end()) - best.begin());
	for (int s = steps - 1; s >= 0; s--)
	{
		curve.period[s] = PeriodOfState(state);
		curve.strength += std::max(strengths[s][state], 0.0) / steps;
		state = from[s][state];
	}
	return curve;
}

// Finds the chain of beats with the strongest onsets, in which the distances are close to the local
// period (dynamic programming after D. Ellis, Beat Tracking by Dynamic Programming, 2007)
tSeries ChainOfBeats(const tSeries &onsets, const sTempoCurve &curve, int first, int last)
{
	const double tightness = 100.0;
	const int step = int(tempoStep * frameRate);
	const int length = last - first;
	auto periodAt = [&](int frame)
	{ return curve.period[std::min(frame / step, int(curve.period.size()) - 1)]; };

	tSeries score(length);
	std::vector<int> before(length, -1);
	for (int i = 0; i < length; i++)
	{
		const double period = periodAt(first + i);
		double highest = -1e30;
		for (int j = std::max(int(i - 2.0 * period), 0); j <= int(i - 0.5 * period); j++)
		{
			const double deviation = log((i - j) / period);
			const double value = score[j] - tightness * deviation * deviation;
			if (value > highest)
			{
				highest = value;
				before[i] = j;
			}
		}
		score[i] = onsets[first + i];
		// a chain may also start here when nothing before was worth it
		if (highest > 0.0)
			score[i] += highest;
		else
			before[i] = -1;
	}

	const int lastPeriod = std::min(int(periodAt(last - 1)) + 1, length);
	int i = int(std::max_element(score.end() - lastPeriod, score.end()) - score.begin());
	tSeries beats;
	for (; i >= 0; i = before[i])
	{
		double position = first + i;
		const int frame = first + i;
		if (frame > 0 && frame + 1 < int(onsets.size()))
		{
			// top of the parabola through the peak
			const double curvature = onsets[frame - 1] - 2.0 * onsets[frame] + onsets[frame + 1];
			if (curvature < 0.0 && onsets[frame] >= onsets[frame - 1]
					&& onsets[frame] >= onsets[frame + 1])
				position += 0.5 * (onsets[frame - 1] - onsets[frame + 1]) / curvature;
		}
		beats.push_back(position);
	}
	std::reverse(beats.begin(), beats.end());
	return beats;
}

// parts of the track without long silence
std::vector<std::pair<int, int>> SoundingParts(const tSeries &loudness)
{
	const int length = int(loudness.size());
	const double limit = 1e-6 * *std::max_element(loudness.begin(), loudness.end());
	const int longestPause = int(1.5 * frameRate);
	std::vector<std::pair<int, int>> parts;
	int start = -1;
	int lastSound = 0;
	for (int i = 0; i < length; i++)
	{
		if (loudness[i] > limit)
		{
			if (start < 0) start = i;
			lastSound = i;
		}
		else if (start >= 0 && i - lastSound > longestPause)
		{
			parts.push_back({start, lastSound + 1});
			start = -1;
		}
	}
	if (start >= 0) parts.push_back({start, lastSound + 1});
	return parts;
}

// distribution of the sound to the 12 notes of the octave between two beats
tSeries NotesBetween(
	const std::vector<float> &samples, int sampleRate, const tSeries &window, double from, double to)
{
	tSeries notes(12, 0.0);
	tSeries data;
	tSeries power;
	const int size = int(window.size());
	const std::int64_t center = std::int64_t((from + to) / 2.0 / frameRate * sampleRate);
	PowerSpectrum(samples, center - size / 2, window, data, power);
	const double binWidth = double(sampleRate) / size;
	for (int i = int(80.0 / binWidth) + 1; i < int(2000.0 / binWidth) && i < size / 2; i++)
	{
		const int note = int(floor(12.0 * log2(i * binWidth / 440.0) + 0.5)) + 120;
		notes[note % 12] += sqrt(power[i]);
	}
	double length = 0.0;
	for (double value : notes)
		length += value * value;
	if (length > 0.0)
	{
		for (double &value : notes)
			value /= sqrt(length);
	}
	return notes;
}

// value related to the average and deviation of the beats around
tSeries Standardize(const tSeries &values)
{
	const int range = 16;
	const int length = int(values.size());
	tSeries squares(length);
	for (int i = 0; i < length; i++)
		squares[i] = values[i] * values[i];
	const tSeries mean = LocalMean(values, range);
	const tSeries meanSquare = LocalMean(squares, range);
	tSeries result(length);
	for (int i = 0; i < length; i++)
	{
		const double deviation = sqrt(std::max(meanSquare[i] - mean[i] * mean[i], 0.0));
		if (deviation > 1e-9) result[i] = (values[i] - mean[i]) / deviation;
	}
	return result;
}

// Finds the number of beats in a bar and the first beats of the bars. They are marked by stronger
// onsets, by the bass and by changes of the harmony.
void DetectBars(const std::vector<float> &samples, int sampleRate, const sOnsets &onsets,
	const tSeries &beats, sBeats &result)
{
	const int count = int(beats.size());
	result.positionInBar.assign(count, 0);
	result.beatsPerBar = 1;
	if (count < 8) return;

	const tSeries window = HannWindow(SizeOfWindow(sampleRate, 0.18));
	std::vector<tSeries> notes(count);
#pragma omp parallel for
	for (int i = 0; i < count; i++)
	{
		const double period = (i + 1 < count) ? beats[i + 1] - beats[i] : beats[i] - beats[i - 1];
		notes[i] =
			NotesBetween(samples, sampleRate, window, beats[i], beats[i] + std::min(period, frameRate));
	}

	tSeries accent(count), bass(count), harmony(count);
	for (int i = 0; i < count; i++)
	{
		accent[i] = HighestAround(onsets.all, beats[i], 4);
		bass[i] = HighestAround(onsets.bass, beats[i], 4);
		if (i > 0)
		{
			double similarity = 0.0;
			for (int note = 0; note < 12; note++)
				similarity += notes[i][note] * notes[i - 1][note];
			harmony[i] = 1.0 - similarity;
		}
	}
	accent = Standardize(accent);
	bass = Standardize(bass);
	harmony = Standardize(harmony);
	tSeries evidence(count);
	for (int i = 0; i < count; i++)
	{
		evidence[i] = 0.15 * accent[i] + 0.45 * bass[i] + 0.4 * harmony[i];
	}
	evidence = Standardize(evidence);

	double bestScore = 0.0;
	for (int beatsPerBar : {3, 4})
	{
		// the position moves by one with every beat; other steps have a price
		const double price = 6.0;
		tSeries score(beatsPerBar, 0.0);
		std::vector<std::vector<int>> from(count, std::vector<int>(beatsPerBar, 0));
		for (int i = 0; i < count; i++)
		{
			tSeries next(beatsPerBar);
			const int strongest = int(std::max_element(score.begin(), score.end()) - score.begin());
			for (int position = 0; position < beatsPerBar; position++)
			{
				from[i][position] = (position + beatsPerBar - 1) % beatsPerBar;
				next[position] = score[from[i][position]];
				if (i > 0 && score[strongest] - price > next[position])
				{
					from[i][position] = strongest;
					next[position] = score[strongest] - price;
				}
				next[position] += (position == 0) ? evidence[i] : -evidence[i] / (beatsPerBar - 1);
			}
			score = next;
		}
		int position = int(std::max_element(score.begin(), score.end()) - score.begin());
		// scaled to the deviation which random accents would give
		const double relative = score[position] / sqrt(double(count) / (beatsPerBar - 1));
		if (relative > bestScore)
		{
			bestScore = relative;
			result.beatsPerBar = beatsPerBar;
			for (int i = count - 1; i >= 0; i--)
			{
				result.positionInBar[i] = position;
				position = from[i][position];
			}
		}
	}
	result.barConfidence = std::min(std::max((bestScore - 2.0) / 6.0, 0.0), 1.0);
	if (result.barConfidence == 0.0)
	{
		// the bars aren't marked: groups of four from the first beat
		result.beatsPerBar = 4;
		for (int i = 0; i < count; i++)
			result.positionInBar[i] = i % 4;
	}
}
} // namespace

sBeats DetectBeats(const std::vector<float> &samples, int sampleRate)
{
	sBeats result;
	if (sampleRate < 1000 || samples.size() < size_t(sampleRate) * 3) return result;

	// the short window gives the exact time, the long one separates the bass and soft notes
	sOnsets onsets = DetectOnsets(samples, sampleRate, 0.04);
	const sOnsets exact = DetectOnsets(samples, sampleRate, 0.0115);
	if (*std::max_element(onsets.loudness.begin(), onsets.loudness.end()) <= 0.0) return result;
	for (size_t i = 0; i < onsets.all.size(); i++)
	{
		onsets.all[i] = 0.4 * onsets.all[i] + 0.35 * exact.all[i] + 0.25 * onsets.bass[i];
	}

	const sTempoCurve curve = FollowTempo(onsets.all);
	tSeries beats;
	for (const std::pair<int, int> &part : SoundingParts(onsets.loudness))
	{
		const double period =
			curve.period[std::min(int(part.first / frameRate / tempoStep), int(curve.period.size()) - 1)];
		if (part.second - part.first < 3.0 * period) continue;
		const tSeries beatsOfPart = ChainOfBeats(onsets.all, curve, part.first, part.second);
		beats.insert(beats.end(), beatsOfPart.begin(), beatsOfPart.end());
	}
	if (beats.size() < 4) return result;

	// part of the beats at which something really starts
	int hits = 0;
	for (double beat : beats)
	{
		if (HighestAround(onsets.all, beat, 3) > 0.8) hits++;
	}
	result.confidence =
		std::min(sqrt(curve.strength * double(hits) / double(beats.size())) * 1.2, 1.0);
	if (result.confidence < lowestConfidence)
	{
		result.confidence = 0.0;
		return result;
	}

	DetectBars(samples, sampleRate, onsets, beats, result);

	tSeries distances;
	for (size_t i = 0; i < beats.size(); i++)
	{
		result.times.push_back(std::max(beats[i] / frameRate - latency, 0.0));
		if (i > 0) distances.push_back(beats[i] - beats[i - 1]);
	}
	// average of all distances which are close to the middle one, so pauses don't matter
	tSeries sorted = distances;
	std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
	const double middle = sorted[sorted.size() / 2];
	double sum = 0.0;
	int number = 0;
	for (double distance : distances)
	{
		if (distance > 0.7 * middle && distance < 1.4 * middle)
		{
			sum += distance;
			number++;
		}
	}
	result.bpm = 60.0 * frameRate * number / sum;
	return result;
}
