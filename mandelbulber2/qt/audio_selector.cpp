/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-22 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * cAudioSelector - This is a file selector widget for audio files.
 */

#include "audio_selector.h"

#include <QMediaPlayer>
#include <QtWidgets/QtWidgets>

#include "ui_audio_selector.h"

#include "src/animation_frames.hpp"
#include "src/audio_track.h"
#include "src/audio_track_collection.h"
#include "src/automated_widgets.hpp"
#include "src/error_message.hpp"
#include "src/initparameters.hpp"
#include "src/keyframes.hpp"
#include "src/synchronize_interface.hpp"

cAudioSelector::cAudioSelector(QWidget *parent) : QWidget(parent), ui(new Ui::cAudioSelector)
{
	ui->setupUi(this);
	automatedWidgets = new cAutomatedWidgets(this);
	automatedWidgets->ConnectSignalsForSlidersInWindow(this);

	ConnectSignals();
	ui->fft->SetScrollBar(ui->fftScrollBar);
	animationFrames = nullptr;
	setAttribute(Qt::WA_DeleteOnClose, true);
	SetStartStopButtonsPlayingStatus(QAudio::IdleState);
}

cAudioSelector::~cAudioSelector()
{
	SynchronizeInterfaceWindow(this, gPar, qInterface::read);

	// the animation is changed by any audio setting of the parameter, by loading or deleting the
	// audio file and by dragging keyframes on the time ruler
	const bool animationChanged = audioTrackChanged || ui->timeRuler->AreKeyframesModified()
																|| GetAudioSettings(gPar) != audioSettingsAtStart;
	emit closed(animationChanged);

	if (audioOutput)
	{
#ifndef NO_AUDIO_OUTPUT
		audioOutput->stop();
#endif
	}

	delete ui;
}

void cAudioSelector::slotLoadAudioFile()
{
	QFileDialog dialog(this);
	dialog.setOption(QFileDialog::DontUseNativeDialog);
	dialog.setFileMode(QFileDialog::ExistingFile);
	dialog.setNameFilter(tr("Audio files (*.wav *.mp3 *.flac *.ogg *.mid *.midi)"));
	dialog.setAcceptMode(QFileDialog::AcceptOpen);
	dialog.setWindowTitle(tr("Select audio file..."));
	if (dialog.exec())
	{
		QStringList filenames = dialog.selectedFiles();
		const QString filename = QDir::toNativeSeparators(filenames.first());

		if (animationFrames)
		{
			audio = animationFrames->GetAudioPtr(parameterName);
		}
		audio->Clear();
		audio->setFramesPerSecond(gPar->Get<double>("keyframe_frames_per_second"));

		ui->text_animsound_soundfile->setText(filename);

		slotPlaybackStop();
		SetStartStopButtonsPlayingStatus(QAudio::IdleState);

		connect(audio.get(), SIGNAL(loadingFinished()), this, SLOT(slotAudioLoaded()));
		audio->LoadAudio(filename);
		if (!audio->getMidiProblem().isEmpty())
		{
			cErrorMessage::showMessage(
				filename + "\n" + audio->getMidiProblem(), cErrorMessage::warningMessage, this);
		}
	}
}

void cAudioSelector::slotAudioLoaded()
{
	audio->setFramesPerSecond(gPar->Get<double>("keyframe_frames_per_second"));
	audio->setSoundDelay(gPar->Get<int>(FullParameterName("sounddelay")));
	audio->calculateFFT();
	ui->waveForm->AssignAudioTrack(audio);
	ui->fft->AssignAudioTrack(audio);
	ui->timeRuler->SetParameters(audio, gKeyframes);
	slotFreqChanged();
	audioSetup();
	SetStartStopButtonsPlayingStatus(QAudio::StoppedState);
	audioTrackChanged = true;
	emit audioLoaded();
}

void cAudioSelector::AssignParameter(const QString &_parameterName)
{
	parameterName = _parameterName;

	setWindowTitle(tr("Set animation controlled by audio file for parameter %1").arg(parameterName));

	RenameWidget(ui->groupCheck_animsound_enable);
	RenameWidget(ui->text_animsound_soundfile);

	QList<QWidget *> listOfWidgets = ui->groupCheck_animsound_enable->findChildren<QWidget *>();

	foreach (QWidget *widget, listOfWidgets)
	{
		RenameWidget(widget);
	}

	SynchronizeInterfaceWindow(this, gPar, qInterface::write);

	// read the settings back from the widgets (as the destructor does), so values rounded by the
	// widgets are not taken as changes
	auto settingsAtStart = std::make_shared<cParameterContainer>(*gPar);
	SynchronizeInterfaceWindow(this, settingsAtStart, qInterface::read);
	audioSettingsAtStart = GetAudioSettings(settingsAtStart);
}

QStringList cAudioSelector::GetAudioSettings(std::shared_ptr<cParameterContainer> par) const
{
	// all "animsound_<setting>_<parameter>" values of this parameter
	QStringList settings;
	const QString suffix = "_" + parameterName;
	for (const QString &name : par->GetListOfParameters())
	{
		if (name.startsWith("animsound_") && name.endsWith(suffix))
			settings.append(name + "=" + par->Get<QString>(name));
	}
	return settings;
}

void cAudioSelector::ConnectSignals() const
{
	connect(ui->pushButton_loadAudioFile, SIGNAL(clicked()), this, SLOT(slotLoadAudioFile()));
	connect(ui->pushButton_delete_audiotrack, SIGNAL(clicked()), this, SLOT(slotDeleteAudioTrack()));
	connect(
		ui->spinbox_animsound_bandwidth, SIGNAL(valueChanged(double)), this, SLOT(slotFreqChanged()));
	connect(
		ui->spinbox_animsound_midfreq, SIGNAL(valueChanged(double)), this, SLOT(slotFreqChanged()));
	connect(
		ui->checkBox_animsound_pitchmode, SIGNAL(stateChanged(int)), this, SLOT(slotFreqChanged()));
	connect(
		ui->groupCheck_animsound_decayfilter, SIGNAL(toggled(bool)), this, SLOT(slotFreqChanged()));
	connect(
		ui->groupCheck_animsound_smoothfilter, SIGNAL(toggled(bool)), this, SLOT(slotFreqChanged()));
	connect(
		ui->groupCheck_animsound_binaryfilter, SIGNAL(toggled(bool)), this, SLOT(slotFreqChanged()));
	connect(ui->pushButton_detect_beat, &QPushButton::clicked, this, &cAudioSelector::slotDetectBeat);
	connect(ui->groupCheck_animsound_beatmode, SIGNAL(toggled(bool)), this, SLOT(slotFreqChanged()));
	connect(
		ui->spinbox_animsound_beatbpm, SIGNAL(valueChanged(double)), this, SLOT(slotFreqChanged()));
	connect(
		ui->spinbox_animsound_beatoffset, SIGNAL(valueChanged(double)), this, SLOT(slotFreqChanged()));
	connect(
		ui->spinboxInt_animsound_beatdivider, SIGNAL(valueChanged(int)), this, SLOT(slotFreqChanged()));
	for (const QComboBox *comboBox : {ui->comboBox_animsound_beatsource,
				 ui->comboBox_animsound_beatlevel, ui->comboBox_animsound_beatshape})
	{
		connect(comboBox, SIGNAL(currentIndexChanged(int)), this, SLOT(slotFreqChanged()));
	}
	for (const QCheckBox *checkBox : {ui->checkBox_animsound_beatbars,
				 ui->checkBox_animsound_motionrelative, ui->checkBox_animsound_motionaccumulate})
	{
		connect(checkBox, SIGNAL(stateChanged(int)), this, SLOT(slotFreqChanged()));
	}
	connect(ui->groupCheck_animsound_motion, SIGNAL(toggled(bool)), this, SLOT(slotFreqChanged()));
	connect(ui->spinbox_animsound_motionattack, SIGNAL(valueChanged(double)), this,
		SLOT(slotFreqChanged()));
	connect(ui->spinbox_animsound_motionrelease, SIGNAL(valueChanged(double)), this,
		SLOT(slotFreqChanged()));
	connect(ui->spinbox_animsound_decaystrength, SIGNAL(valueChanged(double)), this,
		SLOT(slotFreqChanged()));
	connect(ui->spinbox_animsound_smoothstrength, SIGNAL(valueChanged(double)), this,
		SLOT(slotFreqChanged()));
	connect(ui->spinbox_animsound_binarythresh, SIGNAL(valueChanged(double)), this,
		SLOT(slotFreqChanged()));
	connect(ui->spinbox_animsound_binarylength, SIGNAL(valueChanged(double)), this,
		SLOT(slotFreqChanged()));
	connect(ui->comboBox_animsound_midimode, SIGNAL(currentIndexChanged(int)), this,
		SLOT(slotFreqChanged()));
	connect(
		ui->spinboxInt_animsound_midichannel, SIGNAL(valueChanged(int)), this, SLOT(slotFreqChanged()));
	connect(
		this, SIGNAL(frequencyChanged(double, double)), ui->fft, SLOT(slotFreqChanged(double, double)));
	connect(ui->pushButton_playback_start, SIGNAL(clicked()), this, SLOT(slotPlaybackStart()));
	connect(ui->pushButton_playback_stop, SIGNAL(clicked()), this, SLOT(slotPlaybackStop()));
	connect(this, SIGNAL(loadingProgress(QString)), ui->waveForm, SLOT(slotLoadingProgress(QString)));
	connect(
		this, SIGNAL(playPositionChanged(qint64)), ui->animAudioView, SLOT(positionChanged(qint64)));
	connect(ui->audio_position_slider, SIGNAL(sliderMoved(int)), this, SLOT(slotSeekTo(int)));
	connect(ui->fft, SIGNAL(newFrequencySelected(double, double)), this,
		SLOT(slotChangedFrequencyBand(double, double)));
	connect(ui->spinboxInt_animsound_sounddelay, SIGNAL(valueChanged(int)), this,
		SLOT(slotUpdateSoundDelay(int)));
}

void cAudioSelector::RenameWidget(QWidget *widget) const
{
	const QString oldName = widget->objectName();
	const QString newName = oldName + "_" + parameterName;
	widget->setObjectName(newName);
}

void cAudioSelector::slotFreqChanged()
{
	if (audio)
	{
		SynchronizeInterfaceWindow(this, gPar, qInterface::read);
		audio->setMidiMode(cAudioTrack::enumMidiMode(gPar->Get<int>(FullParameterName("midimode"))),
			gPar->Get<int>(FullParameterName("midichannel")));
		const double midFreq = gPar->Get<double>(FullParameterName("midfreq"));
		const double bandwidth = gPar->Get<double>(FullParameterName("bandwidth"));
		const bool pitchMode = gPar->Get<bool>(FullParameterName("pitchmode"));
		audio->calculateAnimation(midFreq, bandwidth, pitchMode);
		const sAudioSyncSettings sync = cAudioTrackCollection::ReadSyncSettings(
			gPar, [this](const QString &name) { return FullParameterName(name); });
		audio->applySyncSource(sync);
		if (gPar->Get<bool>(FullParameterName("binaryfilter")))
		{
			audio->binaryFilter(gPar->Get<double>(FullParameterName("binarythresh")),
				gPar->Get<int>(FullParameterName("binarylength")));
		}
		if (gPar->Get<bool>(FullParameterName("decayfilter")))
		{
			audio->decayFilter(gPar->Get<double>(FullParameterName("decaystrength")));
		}
		if (gPar->Get<bool>(FullParameterName("smoothfilter")))
		{
			audio->smoothFilter(gPar->Get<double>(FullParameterName("smoothstrength")));
		}
		audio->applySyncMotion(sync);
		UpdateBeatInfo(sync);

		ui->animAudioView->UpdateChart(audio);
		emit frequencyChanged(midFreq, bandwidth);
	}
}

void cAudioSelector::slotDetectBeat()
{
	if (!audio || !audio->isLoaded()) return;

	QApplication::setOverrideCursor(Qt::WaitCursor);
	const sConstantTempo tempo = FitConstantTempo(audio->getBeats());
	QApplication::restoreOverrideCursor();

	if (tempo.bpm <= 0.0)
	{
		cErrorMessage::showMessage(
			tr("No regular beat was found in this audio file."), cErrorMessage::warningMessage, this);
		return;
	}
	ui->spinbox_animsound_beatbpm->setValue(tempo.bpm);
	ui->spinbox_animsound_beatoffset->setValue(tempo.firstBeat);
	if (tempo.accuracy < 0.8)
	{
		cErrorMessage::showMessage(
			tr("The tempo of this music changes, so a constant tempo doesn't stay in time.\n"
				 "Use \"Beats of the music\" instead."),
			cErrorMessage::warningMessage, this);
	}
}

void cAudioSelector::UpdateBeatInfo(const sAudioSyncSettings &sync)
{
	const bool music = sync.beatSource == sAudioSyncSettings::beatsOfMusic;
	ui->label_beat_level->setVisible(music);
	ui->comboBox_animsound_beatlevel->setVisible(music);
	ui->checkBox_animsound_beatbars->setVisible(music);
	ui->label_beat_info->setVisible(music);
	ui->label_beat_bpm->setVisible(!music);
	ui->spinbox_animsound_beatbpm->setVisible(!music);
	ui->label_beat_offset->setVisible(!music);
	ui->spinbox_animsound_beatoffset->setVisible(!music);
	ui->pushButton_detect_beat->setVisible(!music);

	if (!sync.useBeats || !music || !audio->isLoaded()) return;
	const sBeats &beats = audio->getBeats();
	if (beats.times.empty())
	{
		ui->label_beat_info->setText(tr("No regular beat was found in this audio file."));
		return;
	}
	const QString reliability = beats.confidence > 0.7		? tr("reliable")
															: beats.confidence > 0.45 ? tr("less reliable")
																												: tr("uncertain");
	ui->label_beat_info->setText(tr("%1 beats, typically %2 per minute, %3 in a bar (%4)")
			.arg(beats.times.size())
			.arg(beats.bpm, 0, 'f', 1)
			.arg(beats.beatsPerBar)
			.arg(reliability));
}

void cAudioSelector::slotPlaybackStart() const
{
	if (audio->isLoaded() && audioOutput)
	{
#ifndef NO_AUDIO_OUTPUT
		// qDebug() << audioOutput->state();
		switch (audioOutput->state())
		{
			case QAudio::ActiveState:
				// play -> pause
				audioOutput->suspend();
				SetStartStopButtonsPlayingStatus(QAudio::SuspendedState);
				break;
			case QAudio::SuspendedState:
				// pause -> resume
				audioOutput->resume();
				SetStartStopButtonsPlayingStatus(QAudio::ActiveState);
				break;
			case QAudio::StoppedState:
				// stopped -> play
				audioOutput->start(playStream.get());
				SetStartStopButtonsPlayingStatus(QAudio::ActiveState);
				break;
			case QAudio::IdleState: qWarning() << "audio not loaded yet!"; break;
			default: break;
		}
#endif
	}
}

void cAudioSelector::audioSetup()
{
#ifndef NO_AUDIO_OUTPUT
	QAudioFormat format;
	format.setSampleRate(audio->getSampleRate());
	format.setChannelCount(1);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	format.setSampleSize(32);
	format.setCodec("audio/pcm");
	format.setByteOrder(QAudioFormat::LittleEndian);
	format.setSampleType(QAudioFormat::Float);

	audioOutput.reset(new QAudioOutput(format, this));
#else
	format.setSampleFormat(QAudioFormat::Float);

	audioOutput.reset(new QAudioSink(format, this));
#endif

	audioOutput->setVolume(1.0);
	// audioOutput->setNotifyInterval(50);

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	connect(audioOutput.get(), SIGNAL(notify()), this, SLOT(slotPlayPositionChanged()));
#else
	connect(&timer, &QTimer::timeout, this, &cAudioSelector::slotTimerTimeout);
	timer.start(200);
#endif

	connect(audioOutput.get(), SIGNAL(stateChanged(QAudio::State)), this,
		SLOT(slotPlaybackStateChanged(QAudio::State)));

	playBuffer = QByteArray(
		reinterpret_cast<char *>(audio->getRawAudio()), int(audio->getLength() * sizeof(float)));

	playStream.reset(new QBuffer(&playBuffer));
	playStream->open(QIODevice::ReadOnly);
//	slotPlayPositionChanged();
#endif
}

void cAudioSelector::slotPlaybackStop()
{
	if (audioOutput)
	{
#ifndef NO_AUDIO_OUTPUT
		// audioOutput->stop();
#endif
		audioSetup();
		SetStartStopButtonsPlayingStatus(QAudio::StoppedState);
	}
}

void cAudioSelector::slotSeekTo(int position)
{
	if (playStream != nullptr)
	{
		qint64 targetPos = position * playStream->size() / ui->audio_position_slider->maximum();
		const qint64 chunkSize = 1024; // seek can only be a multiple of chunkSize
		targetPos = (targetPos / chunkSize) * chunkSize;
		playStream->seek(targetPos);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
		slotPlayPositionChanged(false);
#endif
	}
}

QString cAudioSelector::FullParameterName(const QString &name) const
{
	return QString("animsound_") + name + "_" + parameterName;
}

void cAudioSelector::AssignAnimation(std::shared_ptr<cAnimationFrames> _animationFrames)
{
	animationFrames = _animationFrames;
	if (animationFrames && !parameterName.isEmpty())
	{
		audio = animationFrames->GetAudioPtr(parameterName);
		connect(audio.get(), SIGNAL(loadingProgress(QString)), this, SIGNAL(loadingProgress(QString)));
		connect(audio.get(), SIGNAL(loadingFailed()), ui->waveForm, SLOT(slotLoadingFailed()));

		if (audio->isLoaded())
		{
			audio->setFramesPerSecond(gPar->Get<double>("keyframe_frames_per_second"));
			audio->setSoundDelay(gPar->Get<int>(FullParameterName("sounddelay")));
			audio->calculateFFT();
			ui->waveForm->AssignAudioTrack(audio);
			ui->fft->AssignAudioTrack(audio);
			ui->timeRuler->SetParameters(audio, gKeyframes);
			slotFreqChanged();
			audioSetup();
			SetStartStopButtonsPlayingStatus(QAudio::StoppedState);
		}
	}
}

void cAudioSelector::slotDeleteAudioTrack()
{
	audio->Clear();
	ui->waveForm->AssignAudioTrack(audio);
	ui->fft->AssignAudioTrack(audio);
	audio->setSoundDelay(gPar->Get<int>(FullParameterName("sounddelay")));
	ui->timeRuler->SetParameters(audio, gKeyframes);
	ui->text_animsound_soundfile->setText("");
	slotFreqChanged();
	slotPlaybackStop();
	audioTrackChanged = true;
	emit audioLoaded();
}

void cAudioSelector::slotPlayPositionChanged(bool updateSlider)
{
	// the scroll-indicator logic below is only built for Qt < 6.0
	Q_UNUSED(updateSlider);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#ifndef NO_AUDIO_OUTPUT
	// set scroll indicator to current position
	const int viewOuterWidth = ui->scrollArea->width();
	const int viewInnerWidth = ui->scrollAreaWidgetContents->width();
	const double overScrollPercent = (1.0 * viewOuterWidth / viewInnerWidth) / 2.0;
	const int width = ui->scrollArea->horizontalScrollBar()->maximum();
	const double totalLengthSecs = 1.0 * audio->getLength() / audio->getSampleRate();
	const double processedSecs = 1.0 * totalLengthSecs * playStream->pos() / playStream->size();
	const double percentRuntime = processedSecs / totalLengthSecs;
	const int x = int(width * ((1.0 + overScrollPercent * 2) * percentRuntime - overScrollPercent));
	ui->scrollArea->horizontalScrollBar()->setValue(x);

	// set text of current position and slider progress
	QDateTime dateTime;
	dateTime.setSecsSinceEpoch(uint(processedSecs));
	const QString processedString = dateTime.toUTC().toString("hh:mm:ss");

	dateTime.setSecsSinceEpoch(uint(totalLengthSecs));
	const QString totalLengthString = dateTime.toUTC().toString("hh:mm:ss");
	ui->label_time->setText(QObject::tr("%1 / %2").arg(processedString, totalLengthString));
	if (updateSlider)
		ui->audio_position_slider->setValue(int(percentRuntime * ui->audio_position_slider->maximum()));

	emit playPositionChanged(int(processedSecs * 1000));
#endif
#endif
}

void cAudioSelector::slotTimerTimeout()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#ifndef NO_AUDIO_OUTPUT
	// set scroll indicator to current position
	const int viewOuterWidth = ui->scrollArea->width();
	const int viewInnerWidth = ui->scrollAreaWidgetContents->width();
	const double overScrollPercent = (1.0 * viewOuterWidth / viewInnerWidth) / 2.0;
	const int width = ui->scrollArea->horizontalScrollBar()->maximum();
	const double totalLengthSecs = 1.0 * audio->getLength() / audio->getSampleRate();
	const double processedSecs = 1.0 * totalLengthSecs * playStream->pos() / playStream->size();
	const double percentRuntime = processedSecs / totalLengthSecs;
	const int x = int(width * ((1.0 + overScrollPercent * 2) * percentRuntime - overScrollPercent));
	ui->scrollArea->horizontalScrollBar()->setValue(x);

	// set text of current position and slider progress
	QDateTime dateTime;
	dateTime.setSecsSinceEpoch(uint(processedSecs));
	const QString processedString = dateTime.toUTC().toString("hh:mm:ss");

	dateTime.setSecsSinceEpoch(uint(totalLengthSecs));
	const QString totalLengthString = dateTime.toUTC().toString("hh:mm:ss");
	ui->label_time->setText(QObject::tr("%1 / %2").arg(processedString, totalLengthString));

	ui->audio_position_slider->setValue(int(percentRuntime * ui->audio_position_slider->maximum()));

	emit playPositionChanged(int(processedSecs * 1000));

	timer.start(200);
#endif
#endif
}

void cAudioSelector::slotPlaybackStateChanged(QAudio::State state) const
{
	if (state == QAudio::StoppedState || state == QAudio::IdleState)
	{
		SetStartStopButtonsPlayingStatus(QAudio::StoppedState);
	}
}

void cAudioSelector::SetStartStopButtonsPlayingStatus(QAudio::State state) const
{
	if (state == QAudio::ActiveState)
	{
		ui->pushButton_playback_start->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
		ui->pushButton_playback_start->setText(tr("Pause Audio"));
	}
	else
	{
		ui->pushButton_playback_start->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
		ui->pushButton_playback_start->setText(tr("Play Audio"));
	}

	ui->pushButton_playback_start->setEnabled(state != QAudio::IdleState);
	ui->pushButton_playback_stop->setEnabled(
		state == QAudio::ActiveState || state == QAudio::SuspendedState);
}

void cAudioSelector::slotChangedFrequencyBand(double midFreq, double bandWidth) const
{
	ui->spinbox_animsound_midfreq->setValue(midFreq);
	ui->spinbox_animsound_bandwidth->setValue(bandWidth);
}

void cAudioSelector::slotUpdateSoundDelay(int delay)
{
	if (audio)
	{
		SynchronizeInterfaceWindow(this, gPar, qInterface::read);
		audio->setSoundDelay(delay);
		ui->timeRuler->SetParameters(audio, gKeyframes);
	}
}
