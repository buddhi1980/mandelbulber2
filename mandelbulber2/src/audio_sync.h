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
 * Conversion of beats and sound levels to curves which move with the music
 */

#ifndef MANDELBULBER2_SRC_AUDIO_SYNC_H_
#define MANDELBULBER2_SRC_AUDIO_SYNC_H_

#include <vector>

#include "beat_detection.h"

struct sAudioSyncSettings
{
	enum enumBeatSource
	{
		beatsOfMusic = 0,
		constantTempo = 1,
	};
	enum enumBeatLevel
	{
		halfTempo = 0,
		detectedTempo = 1,
		doubleTempo = 2,
	};
	enum enumBeatShape
	{
		beatImpulses = 0,
		beatSwing = 1,
	};

	// beats
	bool useBeats = false;
	enumBeatSource beatSource = beatsOfMusic;
	enumBeatLevel beatLevel = detectedTempo;
	bool firstBeatsOfBars = false;
	int everyNthBeat = 1;
	enumBeatShape beatShape = beatImpulses;
	double bpm = 120.0;			// for constant tempo
	double firstBeat = 0.0; // seconds, for constant tempo

	// motion
	bool useMotion = false;
	bool relativeLevel = false;
	double attack = 0.0;	// seconds
	double release = 0.0; // seconds
	bool accumulate = false;
};

// times of the beats selected by the settings, in seconds
std::vector<double> SelectBeats(
	const sAudioSyncSettings &settings, const sBeats &beats, double lengthOfTrack);

struct sConstantTempo
{
	double bpm = 0.0;
	double firstBeat = 0.0; // seconds
	double accuracy = 0.0;	// 1 - all beats are exactly in time, 0 - the tempo isn't constant
};

// constant tempo which fits best to the beats of the whole track
sConstantTempo FitConstantTempo(const sBeats &beats);

// Curve with the value 1 at the beats. The shape is calculated from the exact times, so it isn't
// moved to the nearest frame when a beat is between two frames.
std::vector<float> BeatCurve(const sAudioSyncSettings &settings, const std::vector<double> &beats,
	int numberOfFrames, double framesPerSecond);

// Relates the level to the average of the seconds around, so quiet and loud parts of the music give
// the same motion. The result is between 0 and 1.
void MakeLevelRelative(std::vector<float> &values, double framesPerSecond);

// The curve rises before every peak and falls after it, so the peaks stay at their places
void ApplyAttackAndRelease(
	std::vector<float> &values, double framesPerSecond, double attack, double release);

// Sum of the values over the time in seconds. A parameter then moves with a speed which depends on
// the sound, instead of jumping with it.
void Accumulate(std::vector<float> &values, double framesPerSecond);

#endif /* MANDELBULBER2_SRC_AUDIO_SYNC_H_ */
