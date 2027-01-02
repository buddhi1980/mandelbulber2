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
 * Conversion of beats and sound levels to curves which move with the music
 */

#include "audio_sync.h"

#include <algorithm>
#include <cmath>

namespace
{
const double pi = 3.14159265358979323846;

// Beats with half or double tempo
sBeats ChangeLevel(const sBeats &beats, sAudioSyncSettings::enumBeatLevel level)
{
	if (level == sAudioSyncSettings::detectedTempo) return beats;

	sBeats result = beats;
	result.times.clear();
	result.positionInBar.clear();
	const size_t count = beats.times.size();
	if (level == sAudioSyncSettings::halfTempo)
	{
		// with an even number of beats in a bar the first beat of the bar has to stay
		const bool evenBars = beats.beatsPerBar % 2 == 0;
		if (evenBars) result.beatsPerBar /= 2;
		for (size_t i = 0; i < count; i++)
		{
			const int number = evenBars ? beats.positionInBar[i] : int(i);
			if (number % 2 != 0) continue;
			result.times.push_back(beats.times[i]);
			result.positionInBar.push_back(number / 2 % std::max(result.beatsPerBar, 1));
		}
	}
	else
	{
		result.beatsPerBar *= 2;
		const double longest = beats.bpm > 0.0 ? 1.8 * 60.0 / beats.bpm : 0.0;
		for (size_t i = 0; i < count; i++)
		{
			result.times.push_back(beats.times[i]);
			result.positionInBar.push_back(beats.positionInBar[i] * 2);
			// not in the pauses
			if (i + 1 < count && beats.times[i + 1] - beats.times[i] < longest)
			{
				result.times.push_back(0.5 * (beats.times[i] + beats.times[i + 1]));
				result.positionInBar.push_back(beats.positionInBar[i] * 2 + 1);
			}
		}
	}
	return result;
}
} // namespace

std::vector<double> SelectBeats(
	const sAudioSyncSettings &settings, const sBeats &beats, double lengthOfTrack)
{
	std::vector<double> times;
	const int divider = std::max(settings.everyNthBeat, 1);
	if (settings.beatSource == sAudioSyncSettings::constantTempo)
	{
		if (settings.bpm <= 0.0) return times;
		const double period = 60.0 / settings.bpm * divider;
		for (long long number = 0;; number++)
		{
			// calculated from the number of the beat to avoid a growing rounding error
			const double time = settings.firstBeat + number * period;
			if (time >= lengthOfTrack) break;
			// also a beat which is only a rounding error before the start of the track
			if (time >= -1e-9) times.push_back(std::max(time, 0.0));
		}
		return times;
	}

	const sBeats changed = ChangeLevel(beats, settings.beatLevel);
	int number = 0;
	for (size_t i = 0; i < changed.times.size(); i++)
	{
		if (settings.firstBeatsOfBars && changed.positionInBar[i] != 0) continue;
		if (number % divider == 0) times.push_back(changed.times[i]);
		number++;
	}
	return times;
}

sConstantTempo FitConstantTempo(const sBeats &beats)
{
	sConstantTempo result;
	if (beats.times.size() < 4 || beats.bpm <= 0.0) return result;

	// the beats are directions on a circle with the length of one period; they have the longest sum
	// with the right period
	const double length = beats.times.back() - beats.times.front();
	const double expected = beats.bpm / 60.0;
	const double step = 0.02 / length;
	const int steps = int(0.03 * expected / step) + 1;
	for (int i = -steps; i <= steps; i++)
	{
		const double frequency = expected + i * step;
		double x = 0.0;
		double y = 0.0;
		for (double time : beats.times)
		{
			x += cos(2.0 * pi * frequency * time);
			y += sin(2.0 * pi * frequency * time);
		}
		const double accuracy = sqrt(x * x + y * y) / beats.times.size();
		if (accuracy > result.accuracy)
		{
			double phase = atan2(y, x) / (2.0 * pi);
			if (phase < 0.0) phase += 1.0;
			// a first beat which is only a rounding error before the start of the track
			if (phase > 0.98) phase = 0.0;
			result.bpm = frequency * 60.0;
			result.firstBeat = phase / frequency;
			result.accuracy = accuracy;
		}
	}
	return result;
}

std::vector<float> BeatCurve(const sAudioSyncSettings &settings, const std::vector<double> &beats,
	int numberOfFrames, double framesPerSecond)
{
	std::vector<float> curve(std::max(numberOfFrames, 0), 0.0f);
	if (beats.empty() || framesPerSecond <= 0.0) return curve;

	const bool swing = settings.beatShape == sAudioSyncSettings::beatSwing;
	const double attack = settings.useMotion ? settings.attack : 0.0;
	const double release = settings.useMotion ? settings.release : 0.0;

	// usual distance of the beats
	double period = 1.0;
	if (beats.size() > 1)
	{
		std::vector<double> distances;
		for (size_t i = 1; i < beats.size(); i++)
			distances.push_back(beats[i] - beats[i - 1]);
		std::nth_element(distances.begin(), distances.begin() + distances.size() / 2, distances.end());
		period = distances[distances.size() / 2];
	}

	// a beat exactly at the start of a frame belongs to this frame, also with rounding errors
	const double tolerance = 1e-6 / framesPerSecond;
	size_t next = 0; // first beat after the frame
	for (int frame = 0; frame < numberOfFrames; frame++)
	{
		const double time = frame / framesPerSecond;
		while (next < beats.size() && beats[next] <= time + tolerance)
			next++;
		const bool hasPrevious = next > 0;
		const bool hasNext = next < beats.size();
		const double sincePrevious = hasPrevious ? std::max(time - beats[next - 1], 0.0) : 1e10;

		if (swing)
		{
			const double before = sincePrevious;
			const double after = hasNext ? beats[next] - time : 1e10;
			if (before + after <= 2.5 * period)
			{
				// down and up again between two beats
				curve[frame] = float(0.5 + 0.5 * cos(2.0 * pi * before / (before + after)));
			}
			else if (std::min(before, after) < 0.5 * period)
			{
				// it stays down in a pause, before the first and after the last beat
				curve[frame] = float(0.5 + 0.5 * cos(2.0 * pi * std::min(before, after) / period));
			}
			continue;
		}

		double value = 0.0;
		if (hasPrevious && release > 0.0) value = std::max(value, exp(-sincePrevious / release));
		if (hasNext && attack > 0.0) value = std::max(value, exp(-(beats[next] - time) / attack));
		curve[frame] = float(value);
	}

	// without release a beat is one frame long
	if (!swing && release <= 0.0)
	{
		for (double beat : beats)
		{
			const double frame = floor(beat * framesPerSecond + 0.5);
			if (frame >= 0.0 && frame < numberOfFrames) curve[size_t(frame)] = 1.0f;
		}
	}
	return curve;
}

void MakeLevelRelative(std::vector<float> &values, double framesPerSecond)
{
	const int length = int(values.size());
	if (length == 0) return;

	std::vector<double> sum(length + 1, 0.0);
	for (int i = 0; i < length; i++)
	{
		sum[i + 1] = sum[i] + values[i];
	}
	const double average = sum[length] / length;
	if (!(average > 0.0))
	{
		std::fill(values.begin(), values.end(), 0.0f);
		return;
	}

	const int halfWindow = std::max(int(4.0 * framesPerSecond), 1);
	for (int i = 0; i < length; i++)
	{
		const int first = std::max(i - halfWindow, 0);
		const int last = std::min(i + halfWindow + 1, length);
		// the part of the average of the whole track keeps silence silent
		const double local = (sum[last] - sum[first]) / (last - first);
		values[i] = float(values[i] / (local + 0.05 * average));
	}

	// a few extreme peaks shouldn't make everything else small
	std::vector<float> sorted = values;
	const size_t position = size_t(0.95 * (length - 1));
	std::nth_element(sorted.begin(), sorted.begin() + position, sorted.end());
	float highest = sorted[position];
	if (!(highest > 0.0f)) highest = *std::max_element(values.begin(), values.end());
	for (float &value : values)
	{
		value = std::min(value / highest, 1.0f);
	}
}

void ApplyAttackAndRelease(
	std::vector<float> &values, double framesPerSecond, double attack, double release)
{
	auto factor = [&](double seconds)
	{ return seconds > 0.0 ? float(exp(-1.0 / (seconds * framesPerSecond))) : 0.0f; };
	const float fall = factor(release);
	const float rise = factor(attack);
	const int length = int(values.size());
	for (int i = 1; i < length; i++)
	{
		values[i] = std::max(values[i], values[i - 1] * fall);
	}
	for (int i = length - 2; i >= 0; i--)
	{
		values[i] = std::max(values[i], values[i + 1] * rise);
	}
}

void Accumulate(std::vector<float> &values, double framesPerSecond)
{
	double sum = 0.0;
	for (float &value : values)
	{
		sum += value / framesPerSecond;
		value = float(sum);
	}
}
