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
 * Reading of notes from standard MIDI files
 */

#ifndef MANDELBULBER2_SRC_MIDI_FILE_H_
#define MANDELBULBER2_SRC_MIDI_FILE_H_

#include <vector>

#include <QByteArray>

struct sMidiNote
{
	double start; // seconds
	double end;		// seconds
	int note;			// 0 - 127, 69 is A4 (440 Hz)
	int velocity; // 1 - 127
	int channel;	// 1 - 16, 10 is percussion
};

const int midiPercussionChannel = 10;

bool IsMidiFile(const QByteArray &data);

enum enumMidiReadResult
{
	midiReadOk,
	midiReadDamaged,		 // the notes before the damage were read
	midiReadNoNotes,		 // not a valid MIDI file or there are no notes
	midiReadUnsupported, // format 2: independent patterns without a common time
};

// Reads all notes sorted by the start time.
enumMidiReadResult ReadMidiNotes(const QByteArray &data, std::vector<sMidiNote> &notes);

// Simple synthesizer (decaying sine waves, noise for percussion), which gives sound for the
// playback, for the wave form and for the frequency spectrum
std::vector<float> SynthesizeMidiNotes(const std::vector<sMidiNote> &notes, int sampleRate);

// Position of a time on the axis of animation frames. Rounding errors are removed, so that a time
// exactly at the start of a frame is not taken as a part of the previous frame.
double MidiFramePosition(double time, double framesPerSecond);

#endif /* MANDELBULBER2_SRC_MIDI_FILE_H_ */
