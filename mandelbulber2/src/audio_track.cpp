/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-21 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * cAudioTrack - Audio decoder class for animation
 */

#include "audio_track.h"

#include <cstring>

#include <gsl/gsl_errno.h>
#include <gsl/gsl_fft_complex.h>

#include <QAudioDecoder>
#include <QAudioFormat>
#include <QElapsedTimer>
#include <QThread>
#include <QUrl>

#ifndef NO_QT_MULTIMEDIA_AUDIO
// #include <QAudioRecorder>
#endif

#include <QFile>
#include <QFileInfo>
#include <QtCore/QtGlobal>

#include "audio_fft_data.h"
#include "files.h"
#include "netrender.hpp"
#include "write_log.hpp"

// custom includes
#ifdef USE_SNDFILE
#include <sndfile.h>
#endif

cAudioTrack::cAudioTrack(QObject *parent) : QObject(parent)
{
	Clear();
}

cAudioTrack::~cAudioTrack() = default;

void cAudioTrack::Clear()
{
	decoder.reset();

	memoryReserved = false;
	length = 0;
	sampleRate = 44100;
	loaded = false;
	loadingInProgress = false;
	fftCalculated = false;
	framesPerSecond = 30.0;
	numberOfFrames = 0;
	soundDelay = 0;
	maxVolume = 0.0;
	maxFft = 0.0;
	rawAudio.clear();

	fftAudio.clear();
	midiNotes.clear();
	midiProblem.clear();

	animation.clear();
	maxFftArray = cAudioFFTData();
	beats = sBeats();
	beatsDetected = false;
	accumulated = false;
}

void cAudioTrack::LoadAudio(const QString &_filename)
{
	QString filename;
	if (gNetRender->IsClient())
	{
		filename = gNetRender->GetFileFromNetRender(_filename, -1);
	}
	else
	{
		filename = FilePathHelperSounds(_filename);
	}
	// check if file exists
	QFileInfo file(filename);
	if (!(file.exists() && file.isFile())) return;

	WriteLogString("Loading audio started", filename, 2);

	Clear();

	// QString suffix = QFileInfo(filename).suffix();
	loaded = false;

	if (LoadMidi(filename)) return;

#ifdef USE_SNDFILE

	emit loadingProgress(tr("Loading sound file"));
	QApplication::processEvents();
	SNDFILE *infile;
	SF_INFO sfInfo;
	memset(&sfInfo, 0, sizeof(sfInfo));

	if ((infile = sf_open(filename.toLocal8Bit().constData(), SFM_READ, &sfInfo)) == nullptr)
	{
		WriteLogCout(
			"Not able to open input file using libSndFile: " + filename + " Using QAudioDecoder instead",
			1);
		WriteLogCout(sf_strerror(nullptr), 1);
	}
	else
	{
		sampleRate = sfInfo.samplerate;

		if (sfInfo.frames > 0)
		{
			rawAudio.reserve(quint64(sfInfo.frames));
			rawAudio.resize(quint64(sfInfo.frames));

			std::vector<float> tempBuff(sfInfo.frames * sfInfo.channels);
			const sf_count_t readSamples = sf_readf_float(infile, tempBuff.data(), sfInfo.frames);

			for (int64_t i = 0; i < readSamples; i++)
			{
				float sample = 0.0;
				for (int chan = 0; chan < sfInfo.channels; chan++)
				{
					sample += tempBuff[i * sfInfo.channels + chan];
				}
				sample /= sfInfo.channels;
				rawAudio[i] = sample;
				maxVolume = qMax(sample, maxVolume);
			}

			length = readSamples;
		}

		sf_close(infile);
		loaded = true;
		WriteLog("Loading wave file finished", 2);
		emit loadingFinished();
	}

#endif

	if (!loaded)
	{
#ifndef NO_QT_MULTIMEDIA_AUDIO
		emit loadingProgress(tr("Decompressing audio file"));
		QApplication::processEvents();

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
		QAudioFormat desiredFormat;
		desiredFormat.setChannelCount(1);
		desiredFormat.setCodec("audio/x-raw");
		desiredFormat.setSampleType(QAudioFormat::SignedInt);
		desiredFormat.setSampleRate(sampleRate);
		desiredFormat.setSampleSize(16);
#else
		QAudioFormat desiredFormat;
		desiredFormat.setChannelCount(1);
		desiredFormat.setSampleFormat(QAudioFormat::Int16);
		desiredFormat.setSampleRate(sampleRate);
#endif

		decoder.reset(new QAudioDecoder());
		decoder->setAudioFormat(desiredFormat);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
		decoder->setSourceFilename(filename);
#else
		decoder->setSource(QUrl::fromLocalFile(filename));
#endif

		connect(decoder.get(), SIGNAL(bufferReady()), this, SLOT(slotReadBuffer()));
		connect(decoder.get(), SIGNAL(finished()), this, SLOT(slotFinished()));
		connect(decoder.get(), SIGNAL(error(QAudioDecoder::Error)), this,
			SLOT(slotError(QAudioDecoder::Error)));

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		// without a Qt Multimedia backend the decoder can't start and sends no signal at all,
		// so waiting for it would never end
		if (!decoder->isSupported())
		{
			qCritical() << "cAudioTrack::LoadAudio(): no audio decoder available for" << filename;
		}
		else
#endif
		{
			loadingInProgress = true;
			decoder->start();

			QElapsedTimer idleTimer;
			idleTimer.start();
			while (loadingInProgress)
			{
				QApplication::processEvents();
				QThread::msleep(1);

				// stop waiting if the decoder failed or stopped without sending finished()
				if (decoder->error() != QAudioDecoder::NoError) break;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
				if (decoder->isDecoding())
					idleTimer.restart();
				else if (idleTimer.elapsed() > 5000)
					break;
#endif
			}
			loadingInProgress = false;
		}
#endif
	}

	if (!loaded)
	{
		emit loadingFailed();
		return;
	}
}

// returns false when it is not a MIDI file
bool cAudioTrack::LoadMidi(const QString &filename)
{
	QFile file(filename);
	if (!file.open(QIODevice::ReadOnly) || !IsMidiFile(file.peek(4))) return false;

	emit loadingProgress(tr("Loading MIDI file"));
	QApplication::processEvents();

	const enumMidiReadResult result = ReadMidiNotes(file.readAll(), midiNotes);
	switch (result)
	{
		case midiReadOk: break;
		case midiReadDamaged:
			midiProblem = tr("The MIDI file is damaged. Only the notes before the damage are used.");
			break;
		case midiReadNoNotes: midiProblem = tr("There are no notes in the MIDI file."); break;
		case midiReadUnsupported:
			midiProblem = tr("MIDI files of format 2 (independent patterns) are not supported.");
			break;
	}
	if (!midiProblem.isEmpty()) WriteLogString(midiProblem, filename, 1);

	if (!midiNotes.empty())
	{
		sampleRate = 44100;
		rawAudio = SynthesizeMidiNotes(midiNotes, sampleRate);
		length = rawAudio.size();
		for (float sample : rawAudio)
		{
			maxVolume = qMax(sample, maxVolume);
		}
		loaded = true;
		WriteLog("Loading MIDI file finished", 2);
		emit loadingFinished();
	}
	else
	{
		emit loadingFailed();
	}
	return true;
}

void cAudioTrack::slotReadBuffer()
{
	QAudioBuffer audioBuffer = decoder->read();

	// the decoder can deliver another sample rate than the requested one
	const int bufferSampleRate = audioBuffer.format().sampleRate();
	if (bufferSampleRate > 0) sampleRate = bufferSampleRate;

	const qint64 duration = decoder->duration();
	const quint64 totalSamplesApprox = quint64((duration + 1000) * sampleRate / 1000);

	// reservation of memory if length is already known
	if (duration > 0 && !memoryReserved)
	{
		rawAudio.reserve(totalSamplesApprox);
		memoryReserved = true;
	}

	const size_t firstNewSample = rawAudio.size();
	AppendMonoSamples(audioBuffer, rawAudio);
	for (size_t i = firstNewSample; i < rawAudio.size(); i++)
	{
		maxVolume = qMax(rawAudio[i], maxVolume);
	}
	length = rawAudio.size();
	double percent = double(length) / totalSamplesApprox * 100.0;
	Q_UNUSED(percent);
	// emit loadingProgress(percent);
}

namespace
{
// sample formats delivered by QAudioDecoder (the same set in Qt 5 and Qt 6)
enum class enumSampleType
{
	unknown,
	uint8,
	int16,
	int32,
	float32
};

enumSampleType SampleType(const QAudioFormat &format)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	const QAudioFormat::SampleType type = format.sampleType();
	switch (format.sampleSize())
	{
		case 8:
			return type == QAudioFormat::UnSignedInt ? enumSampleType::uint8 : enumSampleType::unknown;
		case 16:
			return type == QAudioFormat::SignedInt ? enumSampleType::int16 : enumSampleType::unknown;
		case 32:
			if (type == QAudioFormat::SignedInt) return enumSampleType::int32;
			return type == QAudioFormat::Float ? enumSampleType::float32 : enumSampleType::unknown;
		default: return enumSampleType::unknown;
	}
#else
	switch (format.sampleFormat())
	{
		case QAudioFormat::UInt8: return enumSampleType::uint8;
		case QAudioFormat::Int16: return enumSampleType::int16;
		case QAudioFormat::Int32: return enumSampleType::int32;
		case QAudioFormat::Float: return enumSampleType::float32;
		default: return enumSampleType::unknown;
	}
#endif
}

// converts one sample to a float in the range -1..1
float NormalizedSample(enumSampleType type, const char *sample)
{
	switch (type)
	{
		case enumSampleType::uint8:
		{
			quint8 value;
			memcpy(&value, sample, sizeof(value));
			return (int(value) - 128) / 128.0f;
		}
		case enumSampleType::int16:
		{
			qint16 value;
			memcpy(&value, sample, sizeof(value));
			return value / 32768.0f;
		}
		case enumSampleType::int32:
		{
			qint32 value;
			memcpy(&value, sample, sizeof(value));
			return float(value / 2147483648.0);
		}
		case enumSampleType::float32:
		{
			float value;
			memcpy(&value, sample, sizeof(value));
			return value;
		}
		default: return 0.0f;
	}
}
} // namespace

void cAudioTrack::AppendMonoSamples(const QAudioBuffer &buffer, std::vector<float> &samples)
{
	const QAudioFormat format = buffer.format();
	const int channels = format.channelCount();
	const qint64 frameCount = buffer.frameCount();
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	const int bytesPerSample = format.sampleSize() / 8;
#else
	const int bytesPerSample = format.bytesPerSample();
#endif
	const enumSampleType type = SampleType(format);
	if (channels <= 0 || frameCount <= 0 || bytesPerSample <= 0 || type == enumSampleType::unknown)
		return;

	const char *data = buffer.constData<char>();
	for (qint64 frame = 0; frame < frameCount; frame++)
	{
		float sum = 0.0f;
		for (int chan = 0; chan < channels; chan++)
		{
			sum += NormalizedSample(type, data + (frame * channels + chan) * bytesPerSample);
		}
		samples.push_back(sum / channels);
	}
}

void cAudioTrack::slotFinished()
{
	loaded = true;
	loadingInProgress = false;
	WriteLog("Loading mp3 file finished", 2);
	emit loadingFinished();
}

float cAudioTrack::getSample(quint64 sampleIndex) const
{
	if (isLoaded() && sampleIndex < length)
	{
		return rawAudio[sampleIndex];
	}
	else
	{
		return 0.0;
	}
}

float cAudioTrack::getAnimation(int frame) const
{
	if (numberOfFrames > 0)
	{
		if (frame < numberOfFrames)
		{
			return animation[frame];
		}
		else
		{
			return animation.last();
		}
	}
	else
	{
		return 0.0f;
	}
}

void cAudioTrack::slotError(QAudioDecoder::Error error)
{
	qCritical() << "cAudioTrack::error" << error;
	loadingInProgress = false;
	emit loadingFailed();
}

#ifdef _MSC_VER
// each OpenMP thread keeps one FFT buffer of 2 * fftSize doubles on its stack
#pragma warning(suppress : 6262)
#endif
void cAudioTrack::calculateFFT()
{
	if (loaded && !fftCalculated && length > cAudioFFTData::fftSize)
	{
		WriteLog("FFT calculation started", 2);
		emit loadingProgress(tr("Calculating FFT"));
		QApplication::processEvents();

		fftAudio.resize(numberOfFrames);

		const int overSample = int(sampleRate / framesPerSecond / cAudioFFTData::fftSize + 2);

#pragma omp parallel for
		for (int frame = 0; frame < numberOfFrames; ++frame)
		{
			cAudioFFTData fftFrame;

			for (int ov = 0; ov < overSample; ov++)
			{
				const int sampleOffset =
					int(qint64(frame * overSample + ov) * sampleRate / framesPerSecond / overSample);

				// prepare complex data for fft transform
				double fftData[cAudioFFTData::fftSize * 2];
				for (int i = 0; i < cAudioFFTData::fftSize; i++)
				{
					fftData[2 * i] =
						double(getSample(i + sampleOffset)) * 0.5
						* (1.0 - cos((2.0 * M_PI * i) / (cAudioFFTData::fftSize - 1))); // Hann window function

					fftData[2 * i + 1] = 0.0;
				}

				// do FFT
				const gsl_complex_packed_array data = fftData;
				gsl_fft_complex_radix2_forward(data, 1, cAudioFFTData::fftSize);

				// write ready FFT data to storage buffer
				for (int i = 0; i < cAudioFFTData::fftSize; i++)
				{
					const float re = fftData[2 * i];
					const float im = fftData[2 * i + 1];
					float absVal = sqrt(re * re + im * im);
					fftFrame.data[i] += absVal / overSample;
					maxFft = qMax(absVal, maxFft);
					maxFftArray.data[i] = qMax(maxFftArray.data[i], absVal);
				}
			}
			fftAudio[frame] = fftFrame;
		}
		fftCalculated = true;
		WriteLog("FFT calculation finished", 2);
	}
}

cAudioFFTData cAudioTrack::getFFTSample(int frame) const
{
	// there is no FFT data when the track is shorter than one FFT window
	if (isLoaded() && frame < numberOfFrames && frame < int(fftAudio.size()))
	{
		return fftAudio[frame];
	}
	else
	{
		return cAudioFFTData();
	}
}

float cAudioTrack::getBand(int frame, double midFreq, double bandwidth, bool pitchMode) const
{
	if (isLoaded() && frame < numberOfFrames && frame < int(fftAudio.size()))
	{
		const cAudioFFTData fft = fftAudio[frame];

		int first = freq2FftPos(midFreq - 0.5 * bandwidth);
		if (first < 0) first = 0;
		int last = freq2FftPos(midFreq + 0.5 * bandwidth);
		if (last > cAudioFFTData::fftSize / 2) last = cAudioFFTData::fftSize / 2;

		float value;

		if (pitchMode)
		{
			double nominator = 0.0;
			double denominator = 0.0;

			for (int i = first; i <= last; i++)
			{
				const double val = i - first;
				const double weight = pow(double(fft.data[i]), 5.0);
				nominator += val * weight;
				denominator += weight;
			}
			value = nominator / (denominator + 0.1) / (last - first + 1);
		}
		else
		{
			double sum = 0.0;
			float maxVal = 0.0;
			for (int i = first; i <= last; i++)
			{
				sum += fft.data[i];
				maxVal += maxFftArray.data[i];
			}
			const int count = last - first + 1;
			maxVal /= count;
			value = sum / count / maxVal;
		}
		return value;
	}
	else
	{
		return 0.0;
	}
}

int cAudioTrack::freq2FftPos(double freq) const
{
	return int(double(cAudioFFTData::fftSize) / double(sampleRate) * freq);
}

void cAudioTrack::setFramesPerSecond(double _framesPerSecond)
{
	if (_framesPerSecond != framesPerSecond) fftCalculated = false;

	framesPerSecond = _framesPerSecond;
	numberOfFrames = int(length * framesPerSecond / sampleRate);
}

void cAudioTrack::setMidiMode(enumMidiMode mode, int channel)
{
	midiMode = mode;
	midiChannel = channel;
}

void cAudioTrack::calculateMidiAnimation()
{
	animation.fill(0.0f, numberOfFrames);
	for (const sMidiNote &note : midiNotes)
	{
		// the notes of percussion are numbers of instruments
		if (midiChannel == 0 ? note.channel == midiPercussionChannel : note.channel != midiChannel)
			continue;

		const float value =
			(midiMode == midiNoteLinear)
				? note.note / 127.0f
				: float(pow(2.0, (note.note - 127) / 12.0)); // relative to the highest note

		// all frames in which the note is played, at least one; the highest note counts
		const int first = int(MidiFramePosition(note.start, framesPerSecond));
		const int last = qMax(int(ceil(MidiFramePosition(note.end, framesPerSecond))) - 1, first);
		for (int frame = first; frame <= last && frame < numberOfFrames; frame++)
		{
			animation[frame] = qMax(animation[frame], value);
		}
	}
}

void cAudioTrack::calculateAnimation(double midFreq, double bandwidth, bool pitchMode)
{
	if (isMidi() && midiMode != midiSound)
	{
		calculateMidiAnimation();
		return;
	}

	animation.clear();
	animation.reserve(numberOfFrames);
	for (int i = 0; i < numberOfFrames; i++)
	{
		float value;
		if (i == 0)
			value = getBand(i, midFreq, bandwidth, pitchMode);
		else
			value = 0.5f
							* (getBand(i, midFreq, bandwidth, pitchMode)
								 + getBand(i - 1, midFreq, bandwidth, pitchMode));

		animation.append(value);
	}
}

const sBeats &cAudioTrack::getBeats()
{
	if (loaded && !beatsDetected)
	{
		beats = DetectBeats(rawAudio, sampleRate);
		beatsDetected = true;
	}
	return beats;
}

void cAudioTrack::applySyncSource(const sAudioSyncSettings &settings)
{
	std::vector<float> values;
	if (settings.useBeats)
	{
		const bool detect = settings.beatSource == sAudioSyncSettings::beatsOfMusic;
		const std::vector<double> times =
			SelectBeats(settings, detect ? getBeats() : sBeats(), double(length) / sampleRate);
		values = BeatCurve(settings, times, numberOfFrames, framesPerSecond);
	}
	else if (settings.useMotion && settings.relativeLevel)
	{
		values.assign(animation.begin(), animation.end());
		MakeLevelRelative(values, framesPerSecond);
	}
	else
	{
		return;
	}
	animation = QVector<float>(values.begin(), values.end());
}

void cAudioTrack::applySyncMotion(const sAudioSyncSettings &settings)
{
	accumulated = settings.useMotion && settings.accumulate;
	if (!settings.useMotion) return;

	std::vector<float> values(animation.begin(), animation.end());
	// the curve of the beats already has attack and release
	if (!settings.useBeats)
		ApplyAttackAndRelease(values, framesPerSecond, settings.attack, settings.release);
	if (settings.accumulate) Accumulate(values, framesPerSecond);
	animation = QVector<float>(values.begin(), values.end());
}

void cAudioTrack::decayFilter(double strength)
{
	float value = 0.0f;
	for (int i = 0; i < numberOfFrames; i++)
	{
		if (animation[i] > value)
		{
			value = animation[i];
		}
		else
		{
			value = (animation[i] - value) / strength + value;
		}
		animation[i] = value;
	}
}

void cAudioTrack::smoothFilter(double strength)
{
	float value = 0.0f;
	for (int i = 0; i < numberOfFrames; i++)
	{
		value = (animation[i] - value) / strength + value;
		animation[i] = value;
	}
}

void cAudioTrack::binaryFilter(double thresh, int lengthInput)
{
	float value = 0.0f;
	int count = 0;
	bool counterWasReset = false;
	for (int i = 0; i < numberOfFrames; i++)
	{
		count++;
		if (animation[i] > thresh)
		{
			if (!counterWasReset)
			{
				count = 0;
				counterWasReset = true;
			}
			value = 1.0f;
		}
		else if (count > lengthInput)
		{
			value = 0.0f;
			count = 0;
			counterWasReset = false;
		}
		animation[i] = value;
	}
}

float *cAudioTrack::getRawAudio()
{
	if (isLoaded())
	{
		return rawAudio.data();
	}
	else
	{
		return nullptr;
	}
}
