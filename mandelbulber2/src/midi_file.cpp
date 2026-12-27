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

#include "midi_file.h"

#include <algorithm>
#include <cmath>

namespace
{
const double maxLengthInSeconds = 1800.0;
const double releaseTime = 0.05; // seconds

// Reads big endian numbers. Reading behind the end gives zeros and sets the error flag.
class cMidiReader
{
public:
	cMidiReader(const QByteArray &_data, qint64 _position, qint64 _end)
			: data(_data), position(_position), end(std::min(_end, qint64(_data.size())))
	{
	}
	bool AtEnd() const { return position >= end; }
	bool Error() const { return error; }
	qint64 Position() const { return position; }
	quint32 Read(int bytes)
	{
		quint32 value = 0;
		for (int i = 0; i < bytes; i++)
		{
			if (AtEnd())
			{
				error = true;
				return 0;
			}
			value = (value << 8) | quint8(data.at(position++));
		}
		return value;
	}
	quint32 ReadVariableLength()
	{
		quint32 value = 0;
		for (int i = 0; i < 4; i++)
		{
			const quint32 byte = Read(1);
			value = (value << 7) | (byte & 0x7f);
			if (!(byte & 0x80)) return value;
		}
		error = true;
		return 0;
	}
	void StepBack() { position--; }
	void Skip(qint64 bytes)
	{
		if (bytes > end - position)
		{
			error = true;
			position = end;
		}
		else
		{
			position += bytes;
		}
	}

private:
	const QByteArray &data;
	qint64 position;
	qint64 end;
	bool error = false;
};

struct sNoteEvent
{
	qint64 tick;
	int track;
	int channel;
	int note;
	int velocity; // 0 - end of the note
};

struct sTempoEvent
{
	qint64 tick;
	double secondsPerQuarter;
};

// returns false when the track is damaged; the events read before the damage are kept
bool ReadTrack(cMidiReader &reader, int trackNumber, std::vector<sNoteEvent> &noteEvents,
	std::vector<sTempoEvent> &tempoEvents)
{
	qint64 tick = 0;
	quint32 status = 0;
	while (!reader.AtEnd())
	{
		tick += reader.ReadVariableLength();
		const quint32 byte = reader.Read(1);
		if (reader.Error()) return false;

		if (byte == 0xff) // meta event
		{
			const quint32 type = reader.Read(1);
			const quint32 length = reader.ReadVariableLength();
			if (type == 0x2f) return !reader.Error(); // end of track
			if (type == 0x51 && length == 3)
			{
				const double secondsPerQuarter = reader.Read(3) / 1e6;
				if (!reader.Error() && secondsPerQuarter > 0.0)
					tempoEvents.push_back({tick, secondsPerQuarter});
			}
			else
			{
				reader.Skip(length);
			}
			status = 0;
		}
		else if (byte == 0xf0 || byte == 0xf7) // system exclusive
		{
			reader.Skip(reader.ReadVariableLength());
			status = 0;
		}
		else
		{
			if (byte & 0x80)
			{
				status = byte;
			}
			else
			{
				// running status: this is already the first data byte of the same kind of event
				if (status == 0) return false;
				reader.StepBack();
			}

			const int channel = int(status & 0x0f) + 1;
			switch (status & 0xf0)
			{
				case 0x80:
				case 0x90:
				{
					const int note = int(reader.Read(1) & 0x7f);
					const int velocity = int(reader.Read(1) & 0x7f);
					if (reader.Error()) return false;
					noteEvents.push_back(
						{tick, trackNumber, channel, note, (status & 0xf0) == 0x90 ? velocity : 0});
					break;
				}
				case 0xa0: // polyphonic pressure
				case 0xb0: // controller
				case 0xe0: // pitch bend
					reader.Read(2);
					break;
				case 0xc0: // program
				case 0xd0: // channel pressure
					reader.Read(1);
					break;
				default: return false;
			}
		}
		if (reader.Error()) return false;
	}
	return true;
}

double NoteFrequency(int note)
{
	return 440.0 * pow(2.0, (note - 69) / 12.0);
}
} // namespace

bool IsMidiFile(const QByteArray &data)
{
	return data.startsWith("MThd");
}

enumMidiReadResult ReadMidiNotes(const QByteArray &data, std::vector<sMidiNote> &notes)
{
	notes.clear();
	if (!IsMidiFile(data)) return midiReadNoNotes;

	cMidiReader header(data, 4, data.size());
	const quint32 headerLength = header.Read(4);
	const quint32 format = header.Read(2);
	const int expectedTracks = int(header.Read(2));
	const quint32 division = header.Read(2);
	if (header.Error() || headerLength < 6 || division == 0) return midiReadNoNotes;
	if (format == 2) return midiReadUnsupported;

	std::vector<sNoteEvent> noteEvents;
	std::vector<sTempoEvent> tempoEvents;
	int tracks = 0;
	bool damaged = false;
	qint64 position = 8 + qint64(headerLength);
	while (position + 8 <= data.size())
	{
		cMidiReader chunk(data, position + 4, data.size());
		const qint64 length = chunk.Read(4);
		const bool isTrack = data.mid(position, 4) == "MTrk";
		position += 8;
		if (isTrack)
		{
			cMidiReader track(data, position, position + length);
			if (!ReadTrack(track, tracks, noteEvents, tempoEvents)) damaged = true;
			if (position + length > data.size()) damaged = true;
			tracks++;
		}
		position += length;
	}
	if (tracks < expectedTracks) damaged = true; // the end of the file is missing

	// events of all tracks in the order of time; at the same time they stay in the order of the file
	std::stable_sort(noteEvents.begin(), noteEvents.end(),
		[](const sNoteEvent &a, const sNoteEvent &b) { return a.tick < b.tick; });
	std::stable_sort(tempoEvents.begin(), tempoEvents.end(),
		[](const sTempoEvent &a, const sTempoEvent &b) { return a.tick < b.tick; });

	// conversion of ticks to seconds
	const bool isTimeCode = division & 0x8000;
	double secondsPerTick;
	if (isTimeCode)
	{
		const int framesPerSecond = 256 - int(division >> 8); // stored as a negative number
		const int ticksPerFrame = int(division & 0xff);
		if (ticksPerFrame == 0) return midiReadNoNotes;
		// 29 means the drop frame time code with 30000 / 1001 frames per second
		secondsPerTick =
			(framesPerSecond == 29 ? 1001.0 / 30000.0 : 1.0 / framesPerSecond) / ticksPerFrame;
	}
	else
	{
		secondsPerTick = 0.5 / division; // 120 beats per minute until the first tempo event
	}

	size_t nextTempo = 0;
	qint64 lastTick = 0;
	double lastTime = 0.0;
	auto timeOfTick = [&](qint64 tick)
	{
		while (!isTimeCode && nextTempo < tempoEvents.size() && tempoEvents[nextTempo].tick <= tick)
		{
			lastTime += (tempoEvents[nextTempo].tick - lastTick) * secondsPerTick;
			lastTick = tempoEvents[nextTempo].tick;
			secondsPerTick = tempoEvents[nextTempo].secondsPerQuarter / division;
			nextTempo++;
		}
		return lastTime + (tick - lastTick) * secondsPerTick;
	};

	struct sPlaying
	{
		size_t index = 0; // index of the note increased by one
		qint64 tick = 0;
		int track = 0;
	};
	std::vector<sPlaying> playing(17 * 128); // for every channel and note
	double time = 0.0;
	for (const sNoteEvent &event : noteEvents)
	{
		time = timeOfTick(event.tick);
		sPlaying &current = playing[event.channel * 128 + event.note];
		// a note which another track starts right now is not the one that ends here
		if (event.velocity == 0 && current.tick == event.tick && current.track != event.track) continue;
		if (current.index > 0)
		{
			notes[current.index - 1].end = time;
			current.index = 0;
		}
		if (event.velocity > 0)
		{
			notes.push_back({time, -1.0, event.note, event.velocity, event.channel});
			current = {notes.size(), event.tick, event.track};
		}
	}
	for (sMidiNote &note : notes)
	{
		if (note.end < 0.0) note.end = time; // never ended
		note.end = std::min(note.end, maxLengthInSeconds);
	}
	notes.erase(std::remove_if(notes.begin(), notes.end(),
								[](const sMidiNote &note) { return note.start >= maxLengthInSeconds; }),
		notes.end());
	if (notes.empty()) return midiReadNoNotes;
	return damaged ? midiReadDamaged : midiReadOk;
}

double MidiFramePosition(double time, double framesPerSecond)
{
	const double position = time * framesPerSecond;
	const double nearest = round(position);
	return fabs(position - nearest) < 1e-6 ? nearest : position;
}

std::vector<float> SynthesizeMidiNotes(const std::vector<sMidiNote> &notes, int sampleRate)
{
	double length = 0.0;
	for (const sMidiNote &note : notes)
	{
		length = std::max(length, note.end);
	}
	length = std::min(length + 1.0, maxLengthInSeconds);

	std::vector<float> samples(size_t(length * sampleRate), 0.0f);
	quint32 random = 1;
	float highest = 0.0f;
	for (const sMidiNote &note : notes)
	{
		const bool isPercussion = note.channel == midiPercussionChannel;
		const double frequency = NoteFrequency(note.note);
		if (!isPercussion && frequency > sampleRate / 2.0) continue;

		const double duration = isPercussion ? 0.1 : note.end - note.start;
		const double decay = isPercussion ? 40.0 : 1.5;
		const size_t first = size_t(note.start * sampleRate);
		const size_t count = size_t((duration + releaseTime) * sampleRate);
		for (size_t i = 0; i < count && first + i < samples.size(); i++)
		{
			const double t = double(i) / sampleRate;
			double wave;
			if (isPercussion)
			{
				random = random * 1103515245u + 12345u;
				wave = ((random >> 16) & 0x7fff) / 16384.0 - 1.0;
			}
			else
			{
				wave = sin(2.0 * M_PI * frequency * t);
			}
			// short fades at both ends to avoid clicks
			const double fadeIn = std::min(t / 0.005, 1.0);
			const double fadeOut = std::min((duration + releaseTime - t) / releaseTime, 1.0);
			samples[first + i] +=
				float(wave * note.velocity / 127.0 * exp(-decay * t) * fadeIn * std::max(fadeOut, 0.0));
		}
	}
	for (float sample : samples)
	{
		highest = std::max(highest, std::abs(sample));
	}
	if (highest > 0.0f)
	{
		for (float &sample : samples)
		{
			sample *= 0.8f / highest;
		}
	}
	return samples;
}
