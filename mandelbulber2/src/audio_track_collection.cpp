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
 * This class collects all audio tracks (cAudioTrack objects)
 */

#include "audio_track_collection.h"

#include <memory>

#include "audio_track.h"
#include "error_message.hpp"
#include "global_data.hpp"
#include "netrender.hpp"
#include "one_parameter.hpp"
#include "parameters.hpp"
#include "resource_http_provider.hpp"

cAudioTrackCollection::cAudioTrackCollection() = default;

cAudioTrackCollection::~cAudioTrackCollection() = default;

/* Warning! this is fake constructor to avoid copying audio data to cUndo buffers */
cAudioTrackCollection::cAudioTrackCollection(const cAudioTrackCollection &collection)
{
	Q_UNUSED(collection);
	audioTracks.clear();
}

/* Warning! this is fake operator to avoid copying audio data to cUndo buffers */
cAudioTrackCollection &cAudioTrackCollection::operator=(const cAudioTrackCollection &collection)
{
	Q_UNUSED(collection);
	audioTracks.clear();
	return *this;
}

void cAudioTrackCollection::AddAudioTrack(
	const QString fullParameterName, std::shared_ptr<cParameterContainer> params)
{
	if (audioTracks.contains(fullParameterName))
	{
		qCritical() << "cAudioTrackCollection::AddAudioTrack(): element '" << fullParameterName
								<< "' already existed";
	}
	else
	{
		audioTracks.insert(fullParameterName, std::shared_ptr<cAudioTrack>(new cAudioTrack()));
		if (params) // params is nullptr when audio tracks are regenerated
		{
			AddParameters(params, fullParameterName);
		}
	}
}

void cAudioTrackCollection::DeleteAudioTrack(
	const QString fullParameterName, std::shared_ptr<cParameterContainer> params)
{
	if (audioTracks.contains(fullParameterName))
	{
		audioTracks.remove(fullParameterName);
		RemoveParameters(params, fullParameterName);
	}
	else
	{
		qCritical() << "cAudioTrackCollection::DeleteAudioTrack(): element '" << fullParameterName
								<< "' doesn't exist";
	}
}

void cAudioTrackCollection::DeleteAllAudioTracks(std::shared_ptr<cParameterContainer> params)
{
	QStringList listOfAllParameters = audioTracks.keys();

	for (int i = 0; i < listOfAllParameters.length(); i++)
	{
		DeleteAudioTrack(listOfAllParameters.at(i), params);
	}
}

std::shared_ptr<cAudioTrack> cAudioTrackCollection::GetAudioTrackPtr(
	const QString fullParameterName) const
{
	if (audioTracks.contains(fullParameterName))
	{
		return audioTracks[fullParameterName];
	}
	else
	{
		qCritical() << "cAudioTrackCollection::GetAudioTrackPtr(): element '" << fullParameterName
								<< "' doesn't exist";
		return std::shared_ptr<cAudioTrack>(nullptr);
	}
}

void cAudioTrackCollection::AddParameters(
	std::shared_ptr<cParameterContainer> params, const QString parameterName) const
{
	if (!params->IfExists(FullParameterName("enable", parameterName)))
	{
		using namespace parameterContainer;
		params->addParam(
			FullParameterName("midfreq", parameterName), 1000.0, 5.0, 20000.0, morphNone, paramStandard);
		params->addParam(
			FullParameterName("bandwidth", parameterName), 200.0, 5.0, 20000.0, morphNone, paramStandard);
		params->addParam(FullParameterName("additionfactor", parameterName), 1.0, -65535.0, 65535.0,
			morphNone, paramStandard);
		params->addParam(
			FullParameterName("multfactor", parameterName), 1.0, 0.0, 20000.0, morphNone, paramStandard);

		params->addParam(FullParameterName("negative", parameterName), false, morphNone, paramStandard);
		params->addParam(
			FullParameterName("pitchmode", parameterName), false, morphNone, paramStandard);
		params->addParam(FullParameterName("midimode", parameterName), int(cAudioTrack::midiNoteLinear),
			morphNone, paramStandard);
		params->addParam(
			FullParameterName("midichannel", parameterName), 0, 0, 16, morphNone, paramStandard);
		params->addParam(
			FullParameterName("decayfilter", parameterName), false, morphNone, paramStandard);
		params->addParam(
			FullParameterName("smoothfilter", parameterName), false, morphNone, paramStandard);
		params->addParam(
			FullParameterName("binaryfilter", parameterName), false, morphNone, paramStandard);
		params->addParam(FullParameterName("decaystrength", parameterName), 5.0, 0.01, 1000.0,
			morphNone, paramStandard);
		params->addParam(FullParameterName("smoothstrength", parameterName), 5.0, 0.01, 1000.0,
			morphNone, paramStandard);
		params->addParam(
			FullParameterName("binarythresh", parameterName), 0.5, 0.0, 1.0, morphNone, paramStandard);
		params->addParam(
			FullParameterName("binarylength", parameterName), 1, 1, 1000, morphNone, paramStandard);
		params->addParam(FullParameterName("beatmode", parameterName), false, morphNone, paramStandard);
		params->addParam(FullParameterName("beatsource", parameterName),
			int(sAudioSyncSettings::beatsOfMusic), morphNone, paramStandard);
		params->addParam(FullParameterName("beatlevel", parameterName),
			int(sAudioSyncSettings::detectedTempo), morphNone, paramStandard);
		params->addParam(FullParameterName("beatbars", parameterName), false, morphNone, paramStandard);
		params->addParam(
			FullParameterName("beatdivider", parameterName), 1, 1, 1000, morphNone, paramStandard);
		params->addParam(FullParameterName("beatshape", parameterName),
			int(sAudioSyncSettings::beatImpulses), morphNone, paramStandard);
		params->addParam(
			FullParameterName("beatbpm", parameterName), 120.0, 1.0, 1000.0, morphNone, paramStandard);
		params->addParam(FullParameterName("beatoffset", parameterName), 0.0, -1000.0, 1000.0,
			morphNone, paramStandard);
		params->addParam(FullParameterName("motion", parameterName), false, morphNone, paramStandard);
		params->addParam(
			FullParameterName("motionrelative", parameterName), true, morphNone, paramStandard);
		params->addParam(
			FullParameterName("motionattack", parameterName), 0.04, 0.0, 100.0, morphNone, paramStandard);
		params->addParam(FullParameterName("motionrelease", parameterName), 0.25, 0.0, 100.0, morphNone,
			paramStandard);
		params->addParam(
			FullParameterName("motionaccumulate", parameterName), false, morphNone, paramStandard);

		params->addParam(FullParameterName("sounddelay", parameterName), 0, -1000000, 1000000,
			morphNone, paramStandard);

		params->addParam(FullParameterName("enable", parameterName), false, morphNone, paramStandard);
		params->addParam(
			FullParameterName("soundfile", parameterName), QString(""), morphNone, paramStandard);
	}
}

void cAudioTrackCollection::RemoveParameters(
	std::shared_ptr<cParameterContainer> params, const QString parameterName) const
{
	if (params->IfExists(FullParameterName("enable", parameterName)))
	{
		params->DeleteParameter(FullParameterName("bandwidth", parameterName));
		params->DeleteParameter(FullParameterName("midfreq", parameterName));
		params->DeleteParameter(FullParameterName("additionfactor", parameterName));
		params->DeleteParameter(FullParameterName("multfactor", parameterName));
		params->DeleteParameter(FullParameterName("enable", parameterName));
		params->DeleteParameter(FullParameterName("soundfile", parameterName));
		params->DeleteParameter(FullParameterName("negative", parameterName));
		params->DeleteParameter(FullParameterName("pitchmode", parameterName));
		params->DeleteParameter(FullParameterName("midimode", parameterName));
		params->DeleteParameter(FullParameterName("midichannel", parameterName));
		params->DeleteParameter(FullParameterName("decayfilter", parameterName));
		params->DeleteParameter(FullParameterName("smoothfilter", parameterName));
		params->DeleteParameter(FullParameterName("decaystrength", parameterName));
		params->DeleteParameter(FullParameterName("smoothstrength", parameterName));
		params->DeleteParameter(FullParameterName("binaryfilter", parameterName));
		params->DeleteParameter(FullParameterName("binarythresh", parameterName));
		params->DeleteParameter(FullParameterName("binarylength", parameterName));
		params->DeleteParameter(FullParameterName("beatmode", parameterName));
		params->DeleteParameter(FullParameterName("beatsource", parameterName));
		params->DeleteParameter(FullParameterName("beatlevel", parameterName));
		params->DeleteParameter(FullParameterName("beatbars", parameterName));
		params->DeleteParameter(FullParameterName("beatdivider", parameterName));
		params->DeleteParameter(FullParameterName("beatshape", parameterName));
		params->DeleteParameter(FullParameterName("beatbpm", parameterName));
		params->DeleteParameter(FullParameterName("beatoffset", parameterName));
		params->DeleteParameter(FullParameterName("motion", parameterName));
		params->DeleteParameter(FullParameterName("motionrelative", parameterName));
		params->DeleteParameter(FullParameterName("motionattack", parameterName));
		params->DeleteParameter(FullParameterName("motionrelease", parameterName));
		params->DeleteParameter(FullParameterName("motionaccumulate", parameterName));
		params->DeleteParameter(FullParameterName("sounddelay", parameterName));
	}
}

QString cAudioTrackCollection::FullParameterName(
	const QString &nameOfSoundParameter, const QString parameterName) const
{
	return prefix + QString("_") + nameOfSoundParameter + "_" + parameterName;
}

void cAudioTrackCollection::LoadAllAudioFiles(
	std::shared_ptr<cParameterContainer> params, bool reportMissingFiles)
{
	QStringList listOfAllParameters = audioTracks.keys();
	QStringList notLoadedFiles;
	QStringList filesWithoutBeats;
	QStringList damagedFiles;

	for (int i = 0; i < listOfAllParameters.length(); i++)
	{
		QString filename =
			params->Get<QString>(FullParameterName("soundfile", listOfAllParameters.at(i)));

		cResourceHttpProvider httpProvider(filename);
		if (httpProvider.IsUrl()) filename = httpProvider.cacheAndGetFilename();

		if (!filename.isEmpty() && !audioTracks[listOfAllParameters[i]]->isLoaded())
		{
			audioTracks[listOfAllParameters[i]]->Clear();
			audioTracks[listOfAllParameters[i]]->LoadAudio(filename);
			audioTracks[listOfAllParameters[i]]->setFramesPerSecond(
				params->Get<double>("keyframe_frames_per_second"));
			audioTracks[listOfAllParameters[i]]->calculateFFT();

			// an enabled sound animation without its audio file or without beats would render without any
			// effect
			if (reportMissingFiles
					&& params->Get<bool>(FullParameterName("enable", listOfAllParameters.at(i))))
			{
				const QString soundFile =
					params->Get<QString>(FullParameterName("soundfile", listOfAllParameters.at(i)));
				const sAudioSyncSettings sync = ReadSyncSettings(params,
					[&](const QString &name) { return FullParameterName(name, listOfAllParameters.at(i)); });
				const QString midiProblem = audioTracks[listOfAllParameters[i]]->getMidiProblem();

				if (!audioTracks[listOfAllParameters[i]]->isLoaded())
				{
					notLoadedFiles.append(soundFile);
					if (!midiProblem.isEmpty()) notLoadedFiles.last().append("\n" + midiProblem);
				}
				else if (!midiProblem.isEmpty())
				{
					damagedFiles.append(filename + "\n" + midiProblem);
				}
				else if (sync.useBeats && sync.beatSource == sAudioSyncSettings::beatsOfMusic
								 && audioTracks[listOfAllParameters[i]]->getBeats().times.empty())
				{
					filesWithoutBeats.append(soundFile);
				}
			}
		}
	}

	// a NetRender client gets the files from the server, which reports them itself
	if (reportMissingFiles && !notLoadedFiles.isEmpty() && !gNetRender->IsClient())
	{
		notLoadedFiles.removeDuplicates();
		cErrorMessage::showMessage(
			QObject::tr("Can't load audio file for animation by sound!\n") + notLoadedFiles.join("\n"),
			cErrorMessage::errorMessage);
	}
	if (reportMissingFiles && !damagedFiles.isEmpty() && !gNetRender->IsClient())
	{
		damagedFiles.removeDuplicates();
		cErrorMessage::showMessage(damagedFiles.join("\n"), cErrorMessage::warningMessage);
	}
	if (reportMissingFiles && !filesWithoutBeats.isEmpty() && !gNetRender->IsClient())
	{
		filesWithoutBeats.removeDuplicates();
		cErrorMessage::showMessage(
			QObject::tr("No regular beat was found in the audio file for animation by sound!\n")
				+ filesWithoutBeats.join("\n"),
			cErrorMessage::warningMessage);
	}
}

sAudioSyncSettings cAudioTrackCollection::ReadSyncSettings(
	std::shared_ptr<cParameterContainer> params,
	const std::function<QString(const QString &)> &fullName)
{
	sAudioSyncSettings sync;
	sync.useBeats = params->Get<bool>(fullName("beatmode"));
	sync.beatSource = sAudioSyncSettings::enumBeatSource(params->Get<int>(fullName("beatsource")));
	sync.beatLevel = sAudioSyncSettings::enumBeatLevel(params->Get<int>(fullName("beatlevel")));
	sync.firstBeatsOfBars = params->Get<bool>(fullName("beatbars"));
	sync.everyNthBeat = params->Get<int>(fullName("beatdivider"));
	sync.beatShape = sAudioSyncSettings::enumBeatShape(params->Get<int>(fullName("beatshape")));
	sync.bpm = params->Get<double>(fullName("beatbpm"));
	sync.firstBeat = params->Get<double>(fullName("beatoffset"));
	sync.useMotion = params->Get<bool>(fullName("motion"));
	sync.relativeLevel = params->Get<bool>(fullName("motionrelative"));
	sync.attack = params->Get<double>(fullName("motionattack"));
	sync.release = params->Get<double>(fullName("motionrelease"));
	sync.accumulate = params->Get<bool>(fullName("motionaccumulate"));
	return sync;
}

void cAudioTrackCollection::RefreshAllAudioTracks(std::shared_ptr<cParameterContainer> params)
{
	QStringList listOfAllParameters = audioTracks.keys();

	for (int i = 0; i < listOfAllParameters.length(); i++)
	{
		const QString parameterName = listOfAllParameters[i];
		if (audioTracks[parameterName]->isLoaded())
		{
			audioTracks[parameterName]->setFramesPerSecond(
				params->Get<double>("keyframe_frames_per_second"));
			audioTracks[parameterName]->setSoundDelay(
				params->Get<int>(FullParameterName("sounddelay", parameterName)));
			audioTracks[parameterName]->setMidiMode(
				cAudioTrack::enumMidiMode(params->Get<int>(FullParameterName("midimode", parameterName))),
				params->Get<int>(FullParameterName("midichannel", parameterName)));

			audioTracks[parameterName]->calculateFFT();

			const double midFreq = params->Get<double>(FullParameterName("midfreq", parameterName));
			const double bandwidth = params->Get<double>(FullParameterName("bandwidth", parameterName));
			const bool pitchmode = params->Get<bool>(FullParameterName("pitchmode", parameterName));
			audioTracks[parameterName]->calculateAnimation(midFreq, bandwidth, pitchmode);
			const sAudioSyncSettings sync = ReadSyncSettings(
				params, [&](const QString &name) { return FullParameterName(name, parameterName); });
			audioTracks[parameterName]->applySyncSource(sync);

			if (params->Get<bool>(FullParameterName("binaryfilter", parameterName)))
			{
				audioTracks[parameterName]->binaryFilter(
					params->Get<double>(FullParameterName("binarythresh", parameterName)),
					params->Get<int>(FullParameterName("binarylength", parameterName)));
			}
			if (params->Get<bool>(FullParameterName("decayfilter", parameterName)))
			{
				audioTracks[parameterName]->decayFilter(
					params->Get<double>(FullParameterName("decaystrength", parameterName)));
			}
			if (params->Get<bool>(FullParameterName("smoothfilter", parameterName)))
			{
				audioTracks[parameterName]->smoothFilter(
					params->Get<double>(FullParameterName("smoothstrength", parameterName)));
			}
			audioTracks[parameterName]->applySyncMotion(sync);
		}
	}
}
