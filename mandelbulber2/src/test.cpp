/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Sebastian Jennen (jenzebas@gmail.com), Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * class for testing mandelbulber functionality on the cli
 */

#include "test.hpp"

#include <memory>

#include <QSignalSpy>
#include <QTextStream>

#include "animation_flight.hpp"
#include "animation_frames.hpp"
#include "animation_keyframes.hpp"
#include <algorithm>
#include "audio_fft_data.h"
#include "audio_track.h"
#include "camera_path_export.hpp"
#include "camera_path_interpolation.hpp"
#include "camera_target.hpp"
#include "cimage.hpp"
#include "color_gradient.h"
#include "distance_points_export.hpp"
#include "files.h"
#include "headless.h"
#include "initparameters.hpp"
#include "interface.hpp"
#include "keyframes.hpp"
#include "lights.hpp"
#include "image_comparison.hpp"
#include "multi_val.hpp"
#include "netrender.hpp"
#include "netrender_file_receiver.hpp"
#include "objects_tree.h"
#include "opencl_global.h"
#include "opencl_hardware.h"
#include "random.hpp"
#include "regression_test.hpp"
#include "render_data.hpp"
#include "render_image.hpp"
#include "render_job.hpp"
#include "rendering_configuration.hpp"
#include "scheduler.hpp"
#include "settings.hpp"
#include "system.hpp"
#include "system_directories.hpp"
#include "texture.hpp"
#include "write_log.hpp"

QString Test::testFolder()
{
	return systemDirectories.GetDataDirectoryHidden() + ".temporaryTestFolder";
}

void Test::init()
{
	if (QFileInfo::exists(testFolder())) cleanup();
	CreateFolder(testFolder());
}

void Test::cleanup()
{
	QDir(testFolder()).removeRecursively();
}

// start of test cases
void Test::renderExamplesWrapper() const
{
	if (IsBenchmarking())
	{
		QBENCHMARK_ONCE
		{
			renderExamples();
		}
	}
	else
	{
		renderExamples();
	}
}

void Test::renderExamples() const
{
	// this renders the curated examples listed in examples/test_examples.lst in a resolution of
	// 5x5 px and benchmarks the runtime; it replaces iterating over the whole examples folder
	// (~790 files x 3 engine passes) which exceeded the QtTest function timeout on slower machines
	// while adding no coverage beyond the diverse selection (see the header of the list file)
	const QString examplePath =
		QDir::toNativeSeparators(systemDirectories.sharedDir + QDir::separator() + "examples");
	const QString listFileName = examplePath + QDir::separator() + "test_examples.lst";
	QStringList exampleFiles;
	{
		QFile listFile(listFileName);
		QVERIFY2(listFile.open(QIODevice::ReadOnly | QIODevice::Text),
			qPrintable(QString("cannot open test example list: %1").arg(listFileName)));
		QTextStream in(&listFile);
		while (!in.atEnd())
		{
			const QString line = in.readLine().trimmed();
			if (line.isEmpty() || line.startsWith('#')) continue;
			// the list stores paths relative to the examples folder, '/' separators, comments allowed
			exampleFiles << QDir::toNativeSeparators(examplePath + QDir::separator() + line);
		}
	}
	QVERIFY2(exampleFiles.size() >= 100,
		qPrintable(QString("test example list too short: %1 entries").arg(exampleFiles.size())));
	for (const QString &file : exampleFiles)
	{
		QVERIFY2(
			QFile::exists(file), qPrintable(QString("listed test example is missing: %1").arg(file)));
	}

	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer());
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer());
	std::shared_ptr<cAnimationFrames> testAnimFrames(new cAnimationFrames());
	std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());

	testPar->SetContainerName("main");
	InitParams(testPar);
	InitNodeParams(1, testPar);
	/****************** TEMPORARY CODE FOR MATERIALS *******************/

	InitMaterialParams(1, testPar);

	/*******************************************************************/
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}
	bool stopRequest = false;
	std::shared_ptr<cImage> image(
		new cImage(testPar->Get<int>("image_width"), testPar->Get<int>("image_height")));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();

#ifdef USE_OPENCL
	if (gPar->Get<bool>("opencl_enabled"))
	{
		// enable full engine if opencl_mode is set to none
		if (gPar->Get<int>("opencl_mode") == 0)
		{
			gPar->Set<int>("opencl_mode", 3);
		}

		// propagate openCL pars
		testPar->Set<bool>("opencl_enabled", gPar->Get<bool>("opencl_enabled"));
		testPar->Set<int>("opencl_mode", gPar->Get<int>("opencl_mode"));
		testPar->Set<int>("opencl_platform", gPar->Get<int>("opencl_platform"));
		testPar->Set<int>("opencl_device_type", gPar->Get<int>("opencl_device_type"));
		testPar->Set<QString>("opencl_device_list", gPar->Get<QString>("opencl_device_list"));

		// log the opencl params
		WriteLogCout(
			QString("opencl_platform  [%1] ").arg(testPar->Get<int>("opencl_platform")) + "\n", 1);

		WriteLogCout(
			QString("opencl_device_list  [%1] ").arg(testPar->Get<QString>("opencl_device_list")) + "\n",
			1);

		WriteLogCout(QString("opencl_mode  [%1] ").arg(testPar->Get<int>("opencl_mode")) + "\n", 1);

		// rev the engine
		qInstallMessageHandler(myMessageOutput);
		gOpenCl->Reset();
		gOpenCl->openClHardware->ListOpenClPlatforms();
		if (testPar->Get<int>("opencl_platform") >= 0)
		{
			cOpenClDevice::enumOpenClDeviceType deviceType =
				cOpenClDevice::enumOpenClDeviceType(gPar->Get<int>("opencl_device_type"));

			gOpenCl->openClHardware->ListOpenClDevices(testPar->Get<int>("opencl_platform"), deviceType);
			gOpenCl->openClHardware->EnableDevicesByHashList(gPar->Get<QString>("opencl_device_list"));

			gOpenCl->openClHardware->CreateAllContexts(testPar->Get<int>("opencl_platform"), deviceType);
		}
	}
#endif

	int loopRepeats = 1;
#ifdef USE_OPENCL
	if (gPar->Get<bool>("opencl_enabled"))
	{
		loopRepeats = 3;
	}
#endif

	for (const QString &filename : exampleFiles)
	{
		for (int repeat = 0; repeat < loopRepeats; repeat++)
		{
			QString cpuGpuString;

			switch (repeat)
			{
#ifdef USE_OPENCL
				case 0: // GPU mode
				{
					testPar->Set("opencl_mode", 3);
					cpuGpuString = "GPU1";
					break;
				}
				case 1: // GPU mode
				{
					testPar->Set("opencl_mode", 3);
					cpuGpuString = "GPU2";
					break;
				}
				case 2: // CPU mode
				{
					testPar->Set("opencl_mode", 0);
					cpuGpuString = "CPU";
					break;
				}
				default: break;
#else
				case 0: // CPU mode
				{
					cpuGpuString = "CPU";
					break;
				}
				default: break;
#endif
			}

			QElapsedTimer timer;
			timer.start();
			WriteLogCout(cpuGpuString + " trying file: " + filename + "\n", 1);
			cSettings parSettings(cSettings::formatFullText);
			parSettings.BeQuiet(true);
			parSettings.LoadFromFile(filename);
			parSettings.Decode(testPar, testParFractal, testAnimFrames, testKeyframes);

			testPar->Set("image_width", IsBenchmarking() ? difficulty * 2 : 5);
			testPar->Set("image_height", IsBenchmarking() ? difficulty * 2 : 5);
			testPar->Set("DOF_max_noise", testPar->Get<double>("DOF_max_noise") * 10.0);
			testPar->Set("DOF_min_samples", 5);

			double distance = gMainInterface->GetDistanceForPoint(
				testPar->Get<CVector3>("camera"), testPar, testParFractal);

			std::unique_ptr<cRenderJob> renderJob(
				new cRenderJob(testPar, testParFractal, image, 1, &stopRequest));
			renderJob->Init(cRenderJob::still, config);

			if (IsBenchmarking())
				renderJob->Execute();
			else
				QVERIFY2(renderJob->Execute(), "example render failed.");

			qint64 elapsedTime = timer.elapsed();
			if (exampleOutputPath != "")
			{
				QString imgFileName = QDir(exampleOutputPath).absolutePath() + QDir::separator()
															+ QFileInfo(filename).baseName()
															+ QString(" %1 %2ms").arg(cpuGpuString).arg(elapsedTime);
				if (distance < 1e-5) imgFileName += " LOWDIST";

				SaveImage(imgFileName, ImageFileSave::IMAGE_FILE_TYPE_PNG, image, nullptr);
			}

			WriteLog(
				QString("example: %1 rendered in %2 Milliseconds").arg(filename).arg(elapsedTime), 1);
			testPar->PrintListOfParameters();
		}
	}
}

void Test::exportCameraPath() const
{
	// the exported camera path has one row per animation frame with the camera interpolated
	// the same way as for rendering (issue #575)
	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer);
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer);
	std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());
	testPar->SetContainerName("main");
	InitParams(testPar);
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}
	testPar->Set("camera_top", CVector3(0.0, 0.0, 1.0));

	testKeyframes->AddAnimatedParameter("main_camera", testPar, testParFractal);
	testKeyframes->AddAnimatedParameter("main_target", testPar, testParFractal);
	testKeyframes->AddAnimatedParameter("main_fov", testPar, testParFractal);

	// three keyframes: looking along +Y, along -X, and along +X and down by 45 degrees
	const CVector3 cameras[] = {
		CVector3(0.0, -5.0, 0.0), CVector3(5.0, 0.0, 0.0), CVector3(-5.0, 0.0, 5.0)};
	const double fovs[] = {53.13, 40.0, 70.0};
	const CVector3 rotations[] = {
		CVector3(0.0, 0.0, 0.0), CVector3(90.0, 0.0, 0.0), CVector3(-90.0, -45.0, 0.0)};
	const int framesPerKeyframe = 10;
	for (int k = 0; k < 3; k++)
	{
		testPar->Set("camera", cameras[k]);
		testPar->Set("target", CVector3(0.0, 0.0, 0.0));
		testPar->Set("fov", fovs[k]);
		testKeyframes->AddFrame(testPar, testParFractal, framesPerKeyframe);
	}

	const std::vector<sCameraPathFrame> cameraPath =
		CalculateCameraPath(testKeyframes, testPar, testParFractal);
	QCOMPARE(int(cameraPath.size()), testKeyframes->GetTotalNumberOfFrames());
	QVERIFY(int(cameraPath.size()) >= 2 * framesPerKeyframe + 1);

	// the keyframes themselves
	for (int k = 0; k < 3; k++)
	{
		const sCameraPathFrame &frame = cameraPath[k * framesPerKeyframe];
		QCOMPARE(frame.frame, k * framesPerKeyframe);
		QVERIFY((frame.position - cameras[k]).Length() < 1e-9);
		QVERIFY((frame.rotation - rotations[k]).Length() < 1e-6);
		QVERIFY(qAbs(frame.verticalFov - fovs[k]) < 1e-9);
	}

	// the files contain the same values as a direct interpolation of each frame
	for (const QString &extension : {QString("chan"), QString("csv")})
	{
		const QString fileName = testFolder() + QDir::separator() + "camera_path." + extension;
		QString error;
		QVERIFY2(
			ExportCameraPath(fileName, cameraPath, params::perspThreePoint, &error), qPrintable(error));
		QFile file(fileName);
		QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
		QStringList rows = QString(file.readAll()).split('\n', Qt::SkipEmptyParts);
		if (extension == "csv")
		{
			QVERIFY(rows.first().startsWith("#"));
			while (rows.first().startsWith("#"))
				rows.removeFirst();
			QCOMPARE(rows.takeFirst(), QString("frame,x,y,z,yaw,pitch,roll,vfov"));
		}
		QCOMPARE(int(rows.size()), int(cameraPath.size()));

		testKeyframes->ClearMorphCache();
		for (int frameIndex = 0; frameIndex < rows.size(); frameIndex++)
		{
			const QStringList values = rows[frameIndex].split(extension == "csv" ? ',' : ' ');
			QCOMPARE(values.size(), 8);
			QCOMPARE(values[0].toInt(), frameIndex);

			const cAnimationFrames::sAnimationFrame interpolated =
				testKeyframes->GetInterpolatedFrame(frameIndex, testPar, testParFractal);
			const CVector3 camera = interpolated.parameters.Get<CVector3>("main_camera");
			const cCameraTarget cameraTarget(
				camera, interpolated.parameters.Get<CVector3>("main_target"), CVector3(0.0, 0.0, 1.0));
			const CVector3 rotation = cameraTarget.GetRotation() * (180.0 / M_PI);
			const double expected[] = {camera.x, camera.y, camera.z, rotation.x, rotation.y, rotation.z,
				interpolated.parameters.Get<double>("main_fov")};
			for (int i = 0; i < 7; i++)
				QVERIFY2(qAbs(values[i + 1].toDouble() - expected[i]) < 1e-9,
					qPrintable(QString("frame %1 column %2: %3 != %4")
							.arg(frameIndex)
							.arg(i + 1)
							.arg(values[i + 1])
							.arg(expected[i], 0, 'g', 15)));
		}
	}
}

void Test::opticalFlowCameraPath() const
{
	// camera path with a steady speed of the image (issue #961)
	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer);
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer);
	testPar->SetContainerName("main");
	InitParams(testPar);
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}

	struct sKey
	{
		CVector3 camera, target, top;
		int frames;
	};
	const auto createKeyframes = [&](const std::vector<sKey> &keys, bool looped)
	{
		std::shared_ptr<cKeyframes> keyframes(new cKeyframes());
		for (const QString &name : {"main_camera", "main_target", "main_camera_top"})
			keyframes->AddAnimatedParameter(name, testPar, testParFractal);
		for (const sKey &key : keys)
		{
			testPar->Set("camera", key.camera);
			testPar->Set("target", key.target);
			testPar->Set("camera_top", key.top);
			keyframes->AddFrame(testPar, testParFractal, key.frames);
		}
		keyframes->SetLooped(looped);
		keyframes->UpdateFramesIndexesTable();
		return keyframes;
	};
	const auto cameraAt = [&](const std::shared_ptr<cKeyframes> &keyframes, int frameIndex)
	{
		const cAnimationFrames::sAnimationFrame frame =
			keyframes->GetInterpolatedFrame(frameIndex, testPar, testParFractal);
		return cCameraTarget(frame.parameters.Get<CVector3>("main_camera"),
			frame.parameters.Get<CVector3>("main_target"),
			frame.parameters.Get<CVector3>("main_camera_top"));
	};
	// movement of the image: shift of the target and zoom, relative to the size of the view
	const auto imageSpeed = [](const cCameraTarget &a, const cCameraTarget &b)
	{
		return std::hypot(
			2.0 * (b.GetTarget() - a.GetTarget()).Length() / sqrt(a.GetDistance() * b.GetDistance()),
			log(b.GetDistance() / a.GetDistance()));
	};

	const CVector3 up(0.0, 0.0, 1.0);
	const CVector3 detail(0.3, -0.7, 0.2);
	const CVector3 direction(0.6, -0.8, 0.0);
	QCOMPARE(testPar->Get<bool>("keyframe_optical_flow_camera"), false);
	testPar->Set("keyframe_optical_flow_camera", true);

	// from the whole object to a small detail: the speed is the same in all frames
	const std::shared_ptr<cKeyframes> zoom =
		createKeyframes({{CVector3(0.0, -6.0, 0.0), CVector3(0.0, 0.0, 0.0), up, 100},
											{detail + direction * 1e-9, detail, up, 100}},
			false);
	const int lastFrame = zoom->GetTotalNumberOfFrames() - 1;
	QCOMPARE(lastFrame, 100);
	const double firstSpeed = imageSpeed(cameraAt(zoom, 0), cameraAt(zoom, 1));
	QVERIFY(firstSpeed > 0.1);
	for (int i = 1; i < lastFrame; i++)
	{
		const double speed = imageSpeed(cameraAt(zoom, i), cameraAt(zoom, i + 1));
		QVERIFY2(qAbs(speed / firstSpeed - 1.0) < 0.02,
			qPrintable(QString("frame %1: speed %2, at the start %3").arg(i).arg(speed).arg(firstSpeed)));
	}

	// without a movement of the target it is an exponential zoom
	const std::shared_ptr<cKeyframes> straight = createKeyframes(
		{{detail + direction, detail, up, 10}, {detail + direction * 1e-6, detail, up, 10}}, false);
	QVERIFY(qAbs(cameraAt(straight, 5).GetDistance() / 1e-3 - 1.0) < 1e-9);

	// path with rotations, more keyframes and different numbers of frames
	const std::vector<sKey> keys = {{CVector3(0.0, -6.0, 1.0), CVector3(0.0, 0.0, 0.0), up, 20},
		{detail + direction * 1e-3, detail, CVector3(0.3, 0.0, 1.0), 50},
		{detail + direction * 2e-3 + CVector3(0.0, 0.0, 1e-3), detail, CVector3(1.0, 0.0, 0.5), 30},
		{CVector3(4.0, 3.0, 1.0), CVector3(-0.5, 0.2, 0.0), up, 40}};
	for (const bool looped : {false, true})
	{
		const std::shared_ptr<cKeyframes> path = createKeyframes(keys, looped);
		const int total = path->GetTotalNumberOfFrames();
		QCOMPARE(total, looped ? 140 : 101);
		int start = 0;
		for (const sKey &key : keys)
		{
			// the path goes through the keyframes...
			const cCameraTarget expected(key.camera, key.target, key.top);
			const cCameraTarget current = cameraAt(path, start);
			QVERIFY(
				(current.GetCamera() - expected.GetCamera()).Length() < 1e-9 * expected.GetDistance());
			QVERIFY((current.GetTopVector() - expected.GetTopVector()).Length() < 1e-9);

			// ... without a jump of the speed
			if (looped || (start > 0 && start < total - 1))
			{
				const cCameraTarget before = cameraAt(path, (start + total - 1) % total);
				const cCameraTarget after = cameraAt(path, (start + 1) % total);
				const double speedBefore = imageSpeed(before, current);
				const double speedAfter = imageSpeed(current, after);
				// compared with the highest speed close to the keyframe, because the camera stands still at
				// a keyframe where the zoom changes its direction
				double highest = 0.0;
				for (int i = -10; i < 10; i++)
				{
					if (!looped && (start + i < 0 || start + i + 1 >= total)) continue;
					highest = qMax(highest, imageSpeed(cameraAt(path, (start + i + total) % total),
																		cameraAt(path, (start + i + 1 + total) % total)));
				}
				QVERIFY2(qAbs(speedAfter - speedBefore) < 0.3 * highest,
					qPrintable(QString("looped %1 frame %2: speed %3, then %4")
							.arg(looped)
							.arg(start)
							.arg(speedBefore)
							.arg(speedAfter)));
			}
			start += key.frames;
		}
	}

	const auto isFinite = [](const cCameraTarget &c)
	{
		return std::isfinite(c.GetCamera().Length()) && std::isfinite(c.GetTopVector().Length())
					 && c.GetDistance() > 0.0;
	};
	const auto zoomKey = [&](double distance, int frames)
	{ return sKey{detail + direction * distance, detail, up, frames}; };

	// a fast zoom before a long segment: the camera doesn't go closer than the keyframes
	for (const double lastDistance : {1e-9, 1e-8, 1.0})
	{
		const auto path =
			createKeyframes({zoomKey(1.0, 1), zoomKey(1e-9, 120), zoomKey(lastDistance, 1)}, false);
		for (int i = 0; i <= 121; i++)
		{
			const cCameraTarget current = cameraAt(path, i);
			QVERIFY(isFinite(current));
			QVERIFY2(current.GetDistance() > 0.99e-9 && current.GetDistance() < 1.01,
				qPrintable(QString("frame %1: distance %2").arg(i).arg(current.GetDistance())));
		}
		QVERIFY(qAbs(cameraAt(path, 121).GetDistance() / lastDistance - 1.0) < 1e-6);
	}

	// the same for a turn: roll of -6, 0 and 0 degrees
	const auto rollKey = [&](double angle, int frames)
	{
		const double a = angle / 180.0 * M_PI;
		return sKey{CVector3(0.0, -6.0, 0.0), CVector3(), CVector3(sin(a), 0.0, cos(a)), frames};
	};
	const auto roll = createKeyframes({rollKey(-6.0, 1), rollKey(0.0, 120), rollKey(0.0, 1)}, false);
	for (int i = 1; i <= 121; i++)
	{
		const double angle = asin(cameraAt(roll, i).GetTopVector().x) * 180.0 / M_PI;
		QVERIFY2(qAbs(angle) < 1e-6, qPrintable(QString("frame %1: roll %2").arg(i).arg(angle)));
	}

	// a keyframe with the camera at the target doesn't stop the movement between the others
	const auto noDistance =
		createKeyframes({zoomKey(0.0, 10), zoomKey(1.0, 10), zoomKey(4.0, 1)}, false);
	for (int i = 0; i < 20; i++)
	{
		const double distance = cameraAt(noDistance, i).GetDistance();
		QVERIFY2(cameraAt(noDistance, i + 1).GetDistance() > distance,
			qPrintable(QString("frame %1: distance %2").arg(i).arg(distance)));
	}

	// Out of a small detail, and the next targets are much further away (keyframes made by clicks on
	// the view): the camera doesn't fly back first and the speed doesn't jump
	const std::vector<sKey> flyOutKeys = {
		{CVector3(0.69253424453788, -0.720432105534126, 0.414813798702822),
			CVector3(0.691942498965783, -0.721284187369524, 0.414401423225679),
			CVector3(-0.821928006460255, 0.355378710896217, 0.445129558710735), 100},
		{CVector3(0.692143843703988, -0.720845202047788, 0.41451667819911),
			CVector3(0.691753442870097, -0.72125829856145, 0.414219557695399),
			CVector3(-0.783906558164876, 0.398223031359211, 0.476349583143702), 100},
		{CVector3(0.680994907117896, -0.723357374787181, 0.405453856118946),
			CVector3(0.669845970531803, -0.725869547526574, 0.396391034038782),
			CVector3(-0.621923761163927, 0.451230439773271, 0.640001504312088), 100},
		{CVector3(0.647723637821351, -0.73661412089576, 0.381842969643727),
			CVector3(0.614452368524806, -0.749870867004338, 0.358232083168508),
			CVector3(-0.629195216827276, 0.448363661521565, 0.634888498989116), 100}};
	const std::shared_ptr<cKeyframes> flyOut = createKeyframes(flyOutKeys, false);
	for (int i = 0; i < 300; i++)
	{
		const CVector3 start = flyOutKeys[i / 100].camera;
		const CVector3 way = flyOutKeys[i / 100 + 1].camera - start;
		const auto progress = [&](int frame)
		{ return (cameraAt(flyOut, frame).GetCamera() - start).Dot(way) / way.Dot(way); };
		QVERIFY2(progress(i + 1) > progress(i) - 1e-6,
			qPrintable(QString("frame %1: progress %2, then %3").arg(i).arg(progress(i)).arg(progress(i + 1))));
	}
	for (const int frame : {100, 200})
	{
		const CVector3 current = cameraAt(flyOut, frame).GetCamera();
		const double before = (current - cameraAt(flyOut, frame - 1).GetCamera()).Length();
		const double after = (cameraAt(flyOut, frame + 1).GetCamera() - current).Length();
		QVERIFY2(after > 0.0 && qAbs(after / before - 1.0) < 0.2,
			qPrintable(QString("frame %1: speed %2, then %3").arg(frame).arg(before).arg(after)));
	}

	// a neighbour at the same time (a keyframe without frames)
	const auto cameraKey = [&](double time, double distance)
	{ return sCameraKey{time, detail + direction * distance, detail, up}; };
	const sCameraKey sameTime = cameraKey(10.0, 2.0);
	const sCameraKey pathKeys[2] = {cameraKey(10.0, 4.0), cameraKey(20.0, 8.0)};
	const sCameraKey middle =
		InterpolateCameraOpticalFlow(&sameTime, pathKeys[0], pathKeys[1], nullptr, 15.0);
	QVERIFY(qAbs((middle.camera - middle.target).Length() - sqrt(32.0)) < 1e-9);

	// an empty cell of the top vector: the result doesn't depend on the previously rendered frame
	const auto sparseTop =
		createKeyframes({rollKey(0.0, 10), rollKey(0.0, 10), rollKey(90.0, 1)}, false);
	cAnimationFrames::sAnimationFrame sparseFrame = sparseTop->GetFrame(1);
	cOneParameter emptyTop = sparseFrame.parameters.GetAsOneParameter("main_camera_top");
	emptyTop.SetEmpty();
	sparseFrame.parameters.SetFromOneParameter("main_camera_top", emptyTop);
	sparseTop->ModifyFrame(1, sparseFrame);
	CVector3 topAfterSeek[2];
	for (int i = 0; i < 2; i++)
	{
		sparseTop->GetInterpolatedFrameAndConsolidate(i * 20, testPar, testParFractal);
		topAfterSeek[i] = cameraAt(sparseTop, 10).GetTopVector();
	}
	QVERIFY((topAfterSeek[0] - topAfterSeek[1]).Length() < 1e-9);
}

void Test::netrender()
{
	if (IsBenchmarking()) return; // no reasonable generic network benchmark
	// test connection of server / client over localhost
	std::unique_ptr<cNetRender> netRenderServer(new cNetRender(this));
	std::unique_ptr<cNetRender> netRenderClient(new cNetRender(this));
	netRenderServer->SetServer(5555);
	netRenderClient->SetClient("127.0.0.1", 5555);

	QTest::qWait(500);

	netRenderStatus clientStatus = netRenderClient->GetStatus();
	QVERIFY2(clientStatus == netRenderSts_READY,
		QString("client status wrong: should be 'READY' but is '%1'.")
			.arg(cNetRender::GetStatusText(clientStatus))
			.toStdString()
			.c_str());

	QVERIFY2(netRenderServer->GetClientCount() == 1,
		QString("client not connected to server.").toStdString().c_str());
}

void Test::netRenderFileDestination() const
{
	if (IsBenchmarking()) return;
	// the frames which NetRender clients send to the server are saved in the output folder of the
	// animation being rendered, also for a flight animation (issue #755)
	const QString keyframeDir =
		testFolder() + QDir::separator() + "netrenderKeyframes" + QDir::separator();
	const QString flightDir =
		testFolder() + QDir::separator() + "netrenderFlight" + QDir::separator();
	CreateFolder(keyframeDir);
	CreateFolder(flightDir);
	const QString oldKeyframeDir = gPar->Get<QString>("anim_keyframe_dir");
	const QString oldFlightDir = gPar->Get<QString>("anim_flight_dir");
	gPar->Set("anim_keyframe_dir", keyframeDir);
	gPar->Set("anim_flight_dir", flightDir);

	const QByteArray data("frame data");
	cNetRenderFileReceiver receiver;
	auto receive = [&receiver, &data](int clientIndex, const QString &name)
	{
		receiver.ReceiveHeader(clientIndex, data.size(), name);
		receiver.ReceiveChunk(clientIndex, 1, data);
	};

	receive(0, "1_keyframe00001.png"); // keyframe animation is the default
	receiver.SetDestinationDirParameter("anim_flight_dir");
	receive(0, "1_flight00001.png");
	receive(1, "DIR[alpha]2_flight00002.png"); // optional image channel in a subfolder

	gPar->Set("anim_keyframe_dir", oldKeyframeDir);
	gPar->Set("anim_flight_dir", oldFlightDir);

	QVERIFY(QFile::exists(keyframeDir + "keyframe00001.png"));
	QVERIFY(QFile::exists(flightDir + "flight00001.png"));
	QVERIFY(!QFile::exists(keyframeDir + "flight00001.png"));
	QVERIFY(QFile::exists(flightDir + "alpha" + QDir::separator() + "flight00002.png"));
	QVERIFY(!receiver.IsReceiving());
}

void Test::netRenderLineDataSize() const
{
	// a NetRender client declares the length of every rendered line it sends, and the server
	// reads one whole image line of sAllImageData out of it, so a shorter line has to be
	// rejected instead of being read past its end
	const int width = 32;
	const int height = 8;
	std::shared_ptr<cImage> image(new cImage(width, height));
	QVERIFY(image->IsAllocated());
	std::shared_ptr<sRenderData> renderData(new sRenderData());
	// NewLinesArrived() reads the image and the received lines only
	const cRenderer renderer(nullptr, nullptr, renderData, image);

	// one pixel where the image line is 32 pixels wide
	const QByteArray shortLine(qsizetype(sizeof(sAllImageData)), char(0xff));
	renderer.NewLinesArrived(QList<int>({0}), QList<QByteArray>({shortLine}));
	QCOMPARE(image->GetPixelImage(0, 0).R, 0.0f);

	// a line number without its line data
	renderer.NewLinesArrived(QList<int>({1}), QList<QByteArray>());
	QCOMPARE(image->GetPixelImage(0, 1).R, 0.0f);
}

void Test::netRenderFileNameTraversal() const
{
	if (IsBenchmarking()) return;
	// a file name sent by a NetRender client must not be able to place the frame outside the
	// destination folder
	const QString destinationDir =
		testFolder() + QDir::separator() + "netrenderTraversal" + QDir::separator();
	CreateFolder(destinationDir);
	const QString oldKeyframeDir = gPar->Get<QString>("anim_keyframe_dir");
	gPar->Set("anim_keyframe_dir", destinationDir);

	const QByteArray data("frame data");
	cNetRenderFileReceiver receiver;
	auto receive = [&receiver, &data](int clientIndex, const QString &name)
	{
		receiver.ReceiveHeader(clientIndex, data.size(), name);
		receiver.ReceiveChunk(clientIndex, 1, data);
	};

	const QString escaped = testFolder() + QDir::separator() + "escaped.png";
	receive(0, "1_.." + QString(QDir::separator()) + "escaped.png");
	receive(1, "DIR[..]2_escaped.png");
	// a plain name is still accepted
	receive(2, "3_accepted.png");

	gPar->Set("anim_keyframe_dir", oldKeyframeDir);

	QVERIFY(!QFile::exists(escaped));
	QVERIFY(QFile::exists(destinationDir + "accepted.png"));
	QVERIFY(!receiver.IsReceiving());
}

void Test::testFlightWrapper() const
{
	if (IsBenchmarking())
	{
		QBENCHMARK_ONCE
		{
			testFlight();
		}
	}
	else
	{
		testFlight();
	}
}

void Test::testFlight() const
{
	const QString exampleFlightFile =
		QDir::toNativeSeparators(systemDirectories.sharedDir + QDir::separator() + "examples"
														 + QDir::separator() + "flight_anim_menger sponge_3.fract");

	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer());
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer());
	std::shared_ptr<cAnimationFrames> testAnimFrames(new cAnimationFrames());
	std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());

	testPar->SetContainerName("main");
	InitParams(testPar);
	InitNodeParams(1, testPar);
	/****************** TEMPORARY CODE FOR MATERIALS *******************/

	InitMaterialParams(1, testPar);

	/*******************************************************************/
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}
	std::shared_ptr<cImage> image(
		new cImage(testPar->Get<int>("image_width"), testPar->Get<int>("image_height")));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();

	cSettings parSettings(cSettings::formatFullText);
	parSettings.BeQuiet(true);
	parSettings.LoadFromFile(exampleFlightFile);
	parSettings.Decode(testPar, testParFractal, testAnimFrames, testKeyframes);
	testPar->Set("image_width", IsBenchmarking() ? 4 * difficulty : 5);
	testPar->Set("image_height", IsBenchmarking() ? 4 * difficulty : 5);
	testPar->Set("flight_first_to_render", 50);
	testPar->Set("flight_last_to_render", IsBenchmarking() ? 100 : 55);
	testPar->Set("anim_flight_dir", testFolder() + QDir::separator());

	std::unique_ptr<cFlightAnimation> flightAnimation(new cFlightAnimation(
		gMainInterface, testAnimFrames, image, nullptr, testPar, testParFractal, nullptr));
	if (IsBenchmarking())
		flightAnimation->slotRenderFlight();
	else
		QVERIFY2(flightAnimation->slotRenderFlight(), "flight render failed.");
}

// keyframe interpolation with linearly extrapolated end points (issue #695)
void Test::testMorphSplineEnds() const
{
	using namespace parameterContainer;
	if (IsBenchmarking()) return;

	const int subFrames = 100;
	const QList<double> plainValues = {-1.0, 1.0, 4.0, 0.0, 3.0, -2.0, 1.0};
	const QList<double> angleValues = {170.0, -170.0, -150.0, -120.0, -100.0, -90.0, -80.0};
	const int n = plainValues.size();
	const int lastFrame = (n - 1) * subFrames;

	struct sCase
	{
		enumMorphType type;
		bool angular;
		bool spline;
		cMorph::gslSplineType gslType;
	};
	const QList<sCase> cases = {{morphCatMullRom, false, false, cMorph::gslSplineAkima},
		{morphCatMullRomAngle, true, false, cMorph::gslSplineAkima},
		{morphAkima, false, true, cMorph::gslSplineAkima},
		{morphAkimaAngle, true, true, cMorph::gslSplineAkima},
		{morphCubic, false, true, cMorph::gslSplineCubic},
		{morphSteffen, false, true, cMorph::gslSplineSteffen},
		{morphSteffenAngle, true, true, cMorph::gslSplineSteffen}};

	for (const sCase &c : cases)
	{
		const QList<double> &values = c.angular ? angleValues : plainValues;

		// the same data as cKeyframes::InterpolateSingleParameter() makes: the last keyframe has
		// one sub-frame
		auto fillMorph = [&](cMorph &morph, bool extrapolate)
		{
			morph.SetExtrapolateEnds(extrapolate);
			for (int k = 0; k < n; k++)
			{
				cOneParameter par;
				par.Set(0.0, valueDefault);
				par.Set(values[k], valueActual);
				par.SetMorphType(c.type);
				morph.AddData(k, k < n - 1 ? subFrames : 1, par);
			}
		};
		cMorph morphOff;
		cMorph morphOn;
		fillMorph(morphOff, false);
		fillMorph(morphOn, true);
		auto valueAt = [](cMorph &morph, int frame)
		{ return morph.Interpolate(frame).Get<double>(valueActual); };

		// option off: identical to the original algorithm, which repeats the end values
		for (int frame = 0; frame <= lastFrame; frame++)
		{
			const int key = frame / subFrames;
			const double factor = double(frame % subFrames) / subFrames;
			auto v = [&](int k) { return values[qBound(0, k, n - 1)]; };
			double expected;
			if (!c.spline)
			{
				expected = cMorph::CatmullRomInterpolate(
					factor, v(key - 1), v(key), v(key + 1), v(key + 2), c.angular);
			}
			else
			{
				auto sub = [&](int k) { return double(k == n - 1 ? 1 : subFrames); };
				const double base = sub(key);
				double x[6];
				x[2] = 0.0;
				x[3] = 1.0;
				x[4] = x[3] + sub(qMin(key + 1, n - 1)) / base;
				x[5] = x[4] + sub(qMin(key + 2, n - 1)) / base;
				x[1] = x[2] - sub(qMax(key - 1, 0)) / base;
				x[0] = x[1] - sub(qMax(key - 2, 0)) / base;
				expected = morphOff.GslSplineInterpolate(factor, x, v(key - 2), v(key - 1), v(key),
					v(key + 1), v(key + 2), v(key + 3), c.gslType, c.angular);
			}
			QVERIFY2(valueAt(morphOff, frame) == expected, QString("type %1 frame %2: %3 instead of %4")
																											 .arg(c.type)
																											 .arg(frame)
																											 .arg(valueAt(morphOff, frame))
																											 .arg(expected)
																											 .toStdString()
																											 .c_str());
		}

		// option on: interior segments which don't reach beyond the ends are unchanged
		const int reach = c.spline ? 2 : 1; // keyframes needed before the segment start
		for (int key = reach; key < n - 1 - reach; key++)
		{
			for (int frame = key * subFrames; frame < (key + 1) * subFrames; frame++)
			{
				QVERIFY2(valueAt(morphOn, frame) == valueAt(morphOff, frame),
					QString("type %1 frame %2 changed").arg(c.type).arg(frame).toStdString().c_str());
			}
		}

		// option on: the slope at the first and last keyframe is the slope of the end segment
		auto angleDelta = [&](double a, double b)
		{
			double d = a - b;
			if (c.angular) d = remainder(d, 360.0);
			return d;
		};
		const double slopeFirst = angleDelta(valueAt(morphOn, 1), valueAt(morphOn, 0)) * subFrames;
		const double slopeLast =
			angleDelta(valueAt(morphOn, lastFrame), valueAt(morphOn, lastFrame - 1)) * subFrames;
		const double segmentFirst = angleDelta(values[1], values[0]);
		const double segmentLast = angleDelta(values[n - 1], values[n - 2]);
		const double slopeFirstOff = angleDelta(valueAt(morphOff, 1), valueAt(morphOff, 0)) * subFrames;
		qDebug() << "type" << c.type << "first slope off/on/segment" << slopeFirstOff << slopeFirst
						 << segmentFirst << "last slope on/segment" << slopeLast << segmentLast;
		// a natural cubic spline only approaches the segment slope; the others match it
		const double tolerance = c.type == morphCubic ? 0.25 : 0.05;
		if (c.type == morphCubic)
			QVERIFY(fabs(slopeFirst - segmentFirst) < fabs(slopeFirstOff - segmentFirst));
		QVERIFY2(fabs(slopeFirst - segmentFirst) < tolerance * fabs(segmentFirst),
			QString("type %1 first slope %2, expected about %3")
				.arg(c.type)
				.arg(slopeFirst)
				.arg(segmentFirst)
				.toStdString()
				.c_str());
		QVERIFY2(fabs(slopeLast - segmentLast) < tolerance * fabs(segmentLast),
			QString("type %1 last slope %2, expected about %3")
				.arg(c.type)
				.arg(slopeLast)
				.arg(segmentLast)
				.toStdString()
				.c_str());
	}
}

void Test::testKeyframeWrapper() const
{
	if (IsBenchmarking())
	{
		QBENCHMARK_ONCE
		{
			testKeyframe();
		}
	}
	else
	{
		testKeyframe();
	}
}

void Test::testKeyframe() const
{
	const QString exampleKeyframeFile =
		QDir::toNativeSeparators(systemDirectories.sharedDir + QDir::separator() + "examples"
														 + QDir::separator() + "keyframe_anim_mandelbulb.fract");

	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer);
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer);
	std::shared_ptr<cAnimationFrames> testAnimFrames(new cAnimationFrames());
	std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());

	testPar->SetContainerName("main");
	InitParams(testPar);
	InitNodeParams(1, testPar);
	/****************** TEMPORARY CODE FOR MATERIALS *******************/

	InitMaterialParams(1, testPar);

	/*******************************************************************/
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}
	std::shared_ptr<cImage> image(
		new cImage(testPar->Get<int>("image_width"), testPar->Get<int>("image_height")));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();

	cSettings parSettings(cSettings::formatFullText);
	parSettings.BeQuiet(true);
	parSettings.LoadFromFile(exampleKeyframeFile);
	parSettings.Decode(testPar, testParFractal, testAnimFrames, testKeyframes);
	testPar->Set("image_width", IsBenchmarking() ? 4 * difficulty : 5);
	testPar->Set("image_height", IsBenchmarking() ? 4 * difficulty : 5);
	testPar->Set("keyframe_first_to_render", 50);
	testPar->Set("keyframe_last_to_render", IsBenchmarking() ? 100 : 55);
	testPar->Set("anim_keyframe_dir", testFolder() + QDir::separator());

	std::unique_ptr<cKeyframeAnimation> testKeyframeAnimation(new cKeyframeAnimation(
		gMainInterface, testKeyframes, image, nullptr, testPar, testParFractal, nullptr));
	if (IsBenchmarking())
		testKeyframeAnimation->slotRenderKeyframes();
	else
		QVERIFY2(testKeyframeAnimation->slotRenderKeyframes(), "keyframe render failed.");
}

void Test::settingsAuthorText() const
{
	// author text added to the description of saved settings (issue #299)
	const QDateTime first(QDate(2026, 11, 21), QTime(14, 5));
	const QDateTime second(QDate(2027, 1, 2), QTime(9, 30));
	const QString author("by tester %date% %time%");

	QCOMPARE(cSettings::AddAuthorTextToDescription("scene", "", first), QString("scene"));
	QCOMPARE(cSettings::AddAuthorTextToDescription("scene", "  ", first), QString("scene"));
	QCOMPARE(cSettings::AddAuthorTextToDescription("", author, first),
		QString("by tester 2026-11-21 14:05"));
	QCOMPARE(cSettings::AddAuthorTextToDescription("scene\nmore", author, first),
		QString("scene\nmore\nby tester 2026-11-21 14:05"));
	QCOMPARE(cSettings::AddAuthorTextToDescription("scene\n", author, first),
		QString("scene\nby tester 2026-11-21 14:05"));

	// saving again updates the date of the earlier line instead of adding a second one
	const QString saved = cSettings::AddAuthorTextToDescription("scene", author, first);
	QCOMPARE(cSettings::AddAuthorTextToDescription(saved, author, second),
		QString("scene\nby tester 2027-01-02 09:30"));
	QCOMPARE(cSettings::AddAuthorTextToDescription(saved, author, first), saved);

	// text without tokens is added once
	QCOMPARE(
		cSettings::AddAuthorTextToDescription("by tester", "by tester", first), QString("by tester"));
	// a line that only contains the author text is not a match
	QCOMPARE(cSettings::AddAuthorTextToDescription("made by tester", "by tester", first),
		QString("made by tester\nby tester"));
	// regular expression characters in the author text are taken literally
	QCOMPARE(cSettings::AddAuthorTextToDescription("a.b (c)", "a.b (c)", first), QString("a.b (c)"));
	QCOMPARE(cSettings::AddAuthorTextToDescription("axb (c)", "a.b (c)", first),
		QString("axb (c)\na.b (c)"));

	// a line looking like a section header would end the description when loading
	const QString cc = cSettings::AddAuthorTextToDescription("scene", "[CC BY 4.0]", first);
	QCOMPARE(cc, QString("scene\n[CC BY 4.0] "));
	QCOMPARE(cSettings::AddAuthorTextToDescription(cc, "[CC BY 4.0]", second), cc);
}

void Test::migrateUnusedFormulaSlots() const
{
	// without hybrid and boolean mode only the first slot was rendered, but the settings of the
	// other slots must not be lost (issue #1043)
	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer());
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer());
	testPar->SetContainerName("main");
	InitParams(testPar);
	InitMaterialParams(1, testPar);
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}

	cSettings settings(cSettings::formatCondensedText);
	settings.BeQuiet(true);
	settings.LoadFromString(
		"# Mandelbulber settings file\n"
		"# version 2.34\n"
		"# only modified parameters\n"
		"[main_parameters]\n"
		"formula_1 2;\n"
		"formula_2 8;\n"
		"formula_3 10;\n"
		"fractal_position 9 8 7;\n"
		"fractal_rotation 10 20 30;\n"
		"formula_position_2 1 2 3;\n"
		"fractal_enable_2 false;\n"
		"primitive_box_1_enabled true;\n"
		"[fractal_2]\n"
		"power 5;\n");
	QVERIFY(settings.Decode(testPar, testParFractal));

	QMap<int, int> nodeOfSlot;
	for (int nodeId : cObjectsTree::GetDefinedNodeIds(testPar))
	{
		const QStringList definition =
			testPar->Get<QString>(QString("node_%1_definition").arg(nodeId, 4, 10, QChar('0')))
				.split(',');
		QVERIFY(definition.size() >= 5);
		if (definition.at(2).toInt() == int(enumNodeType::fractal))
			nodeOfSlot.insert(definition.at(4).toInt(), nodeId);
	}
	QCOMPARE(nodeOfSlot.keys(), QList<int>({1, 2, 3}));

	auto nodeName = [&nodeOfSlot](int slot, const char *parameter)
	{ return QString("node_%1_%2").arg(nodeOfSlot[slot], 4, 10, QChar('0')).arg(parameter); };
	QVERIFY(testPar->Get<bool>(nodeName(1, "enabled")));
	QVERIFY(!testPar->Get<bool>(nodeName(2, "enabled")));
	QVERIFY(!testPar->Get<bool>(nodeName(3, "enabled")));
	// the global transform belongs to the used formula, a transform stored in an unused slot stays
	QCOMPARE(testPar->Get<CVector3>(nodeName(1, "position")).z, 7.0);
	QCOMPARE(testPar->Get<CVector3>(nodeName(2, "position")).z, 3.0);
	QCOMPARE(testPar->Get<CVector3>(nodeName(1, "rotation")).z, 30.0);
	QCOMPARE(testParFractal->at(1)->Get<double>("power"), 5.0);

	// only the first formula and the primitive are rendered
	cObjectsTree objectsTree;
	objectsTree.CreateNodeDataFromParameters(testPar);
	int leaves = 0;
	for (const cObjectsTree::sNodeDataForRendering &node : objectsTree.GetNodeDataListForRendering())
	{
		if (node.type == enumNodeType::fractal) QCOMPARE(node.userObjectId, 1);
		if (node.type == enumNodeType::fractal || node.type == enumNodeType::primitive) leaves++;
	}
	QCOMPARE(leaves, 2);

	// the animation of N belongs to the formula which was used, in any order of the columns
	for (const char *columns : {"main_N;main_formula_maxiter_1", "main_formula_maxiter_1;main_N"})
	{
		const bool nIsFirst = QString(columns).startsWith("main_N");
		std::shared_ptr<cAnimationFrames> animFrames(new cAnimationFrames());
		std::shared_ptr<cKeyframes> keyframes(new cKeyframes());
		cSettings animated(cSettings::formatCondensedText);
		animated.BeQuiet(true);
		animated.LoadFromString(
			QString("# Mandelbulber settings file\n"
							"# version 2.34\n"
							"# only modified parameters\n"
							"[main_parameters]\n"
							"formula_1 2;\n"
							"formula_2 8;\n"
							"formula_maxiter_2 5;\n"
							"formula_position_2 1 2 3;\n"
							"[keyframes]\n"
							"frame;framesPerKeyframe;%1;main_fractal_position_x;"
							"main_fractal_position_y;main_fractal_position_z\n"
							"0;10;%2;9;8;7\n"
							"1;10;%2;9;8;7\n")
				.arg(columns)
				.arg(nIsFirst ? "100;7" : "7;100"));
		QVERIFY(animated.Decode(testPar, testParFractal, animFrames, keyframes));
		QCOMPARE(keyframes->GetNumberOfFrames(), 2);
		keyframes->GetFrameAndConsolidate(1, testPar, testParFractal);

		for (int nodeId : cObjectsTree::GetDefinedNodeIds(testPar))
		{
			const QString prefix = QString("node_%1_").arg(nodeId, 4, 10, QChar('0'));
			const QStringList definition = testPar->Get<QString>(prefix + "definition").split(',');
			if (definition.at(2).toInt() != int(enumNodeType::fractal)) continue;
			const bool isUsed = definition.at(4) == "1";
			QCOMPARE(testPar->Get<int>(prefix + "formula_maxiter"), isUsed ? 100 : 5);
			QCOMPARE(testPar->Get<CVector3>(prefix + "position").z, isUsed ? 7.0 : 3.0);
		}
	}
}

void Test::settingsFramesColumns() const
{
	// the [keyframes] decoder must never read a row past its last column: column widths come
	// from the header and rows whose cell count does not match the header are rejected.
	// These cases used to run past the end of the cell list in the old DecodeFramesLine
	auto decodedKeyframes = [](const QString &csv)
	{
		std::shared_ptr<cParameterContainer> testPar(new cParameterContainer);
		std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer);
		std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());

		testPar->SetContainerName("main");
		InitParams(testPar);
		InitNodeParams(1, testPar);
		InitMaterialParams(1, testPar);
		for (int i = 0; i < testParFractal->size(); i++)
		{
			testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
			InitFractalParams(testParFractal->at(i));
		}

		// the header parser takes a plain number, so use MANDELBULBER_VERSION here,
		// not MANDELBULBER_VERSION_STRING which carries the -dev suffix
		const QString settings = QString(
			"# Mandelbulber settings file\n# version %1\n"
			"# all parameters\n[keyframes]\n%2")
															 .arg(QString::number(MANDELBULBER_VERSION), csv);

		cSettings parSettings(cSettings::formatFullText);
		parSettings.BeQuiet(true);
		parSettings.LoadFromString(settings);
		parSettings.Decode(testPar, testParFractal, nullptr, testKeyframes);
		return testKeyframes->GetNumberOfFrames();
	};

	// main_camera is a CVector3 declared in a single column: the decoder must not read past
	// the row, it broadcasts the scalar cell onto the vector track instead
	const int n1 = decodedKeyframes("frame;framesPerKeyframe;main_camera\n0;1;3\n");
	QCOMPARE(n1, 1);

	// the same parameter in the three columns the writer emits for it
	const QString wellFormed =
		"frame;framesPerKeyframe;main_camera_x;main_camera_y;main_camera_z\n0;1;3;-6;2\n";
	const int n2 = decodedKeyframes(wellFormed);
	QCOMPARE(n2, 1);

	// a header row with only the "frame" column lacks framesPerKeyframe and is rejected:
	// the old DecodeFramesHeader compared lineSplit[1] before establishing it exists
	const int n3 = decodedKeyframes("frame\n");
	QCOMPARE(n3, 0);
}

void Test::renderSimpleWrapper() const
{
	if (IsBenchmarking())
	{
		QBENCHMARK_ONCE
		{
			renderSimple();
		}
	}
	else
	{
		renderSimple();
	}
}

void Test::renderSimple() const
{
	// this renders an example file in an "usual" resolution of 100x100 px
	// and benchmarks the runtime
	const QString simpleExampleFileName =
		QDir::toNativeSeparators(systemDirectories.sharedDir + QDir::separator() + "examples"
														 + QDir::separator() + "mandelbox001.fract");

	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer());
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer());
	std::shared_ptr<cAnimationFrames> testAnimFrames(new cAnimationFrames());
	std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());

	testPar->SetContainerName("main");
	InitParams(testPar);
	InitNodeParams(1, testPar);
	/****************** TEMPORARY CODE FOR MATERIALS *******************/

	InitMaterialParams(1, testPar);

	/*******************************************************************/
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}
	bool stopRequest = false;
	std::shared_ptr<cImage> image(
		new cImage(testPar->Get<int>("image_width"), testPar->Get<int>("image_height")));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();

	cSettings parSettings(cSettings::formatFullText);
	parSettings.BeQuiet(true);
	parSettings.LoadFromFile(simpleExampleFileName);
	parSettings.Decode(testPar, testParFractal, testAnimFrames, testKeyframes);
	testPar->Set("image_width", IsBenchmarking() ? 20 * difficulty : 100);
	testPar->Set("image_height", IsBenchmarking() ? 20 * difficulty : 100);
	std::unique_ptr<cRenderJob> renderJob(
		new cRenderJob(testPar, testParFractal, image, 1, &stopRequest));
	renderJob->Init(cRenderJob::still, config);

	if (IsBenchmarking())
		renderJob->Execute();
	else
		QVERIFY2(renderJob->Execute(), "example render failed.");
}

void Test::renderSceneWithoutObjects() const
{
	// all nodes of the objects tree are disabled, as in the background reference of the randomizer
	// (issue #1177). The render has to finish and show the background.
	const QString exampleFileName =
		QDir::toNativeSeparators(systemDirectories.sharedDir + QDir::separator() + "examples"
														 + QDir::separator() + "mandelbox001.fract");

	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer());
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer());

	testPar->SetContainerName("main");
	InitParams(testPar);
	InitNodeParams(1, testPar);
	InitMaterialParams(1, testPar);
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}

	cSettings parSettings(cSettings::formatFullText);
	parSettings.BeQuiet(true);
	parSettings.LoadFromFile(exampleFileName);
	parSettings.Decode(testPar, testParFractal);
	testPar->Set("image_width", 40);
	testPar->Set("image_height", 40);
	testPar->Set("opencl_enabled", false);

	const QList<int> nodeIds = cObjectsTree::GetDefinedNodeIds(testPar);
	QVERIFY(!nodeIds.isEmpty());
	for (int nodeId : nodeIds)
	{
		testPar->Set(QString("node_%1_enabled").arg(nodeId, 4, 10, QChar('0')), false);
	}

	bool stopRequest = false;
	std::shared_ptr<cImage> image(new cImage(40, 40));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();

	cRenderJob renderJob(testPar, testParFractal, image, 1, &stopRequest);
	QSignalSpy fullyRendered(&renderJob, &cRenderJob::fullyRendered);
	QVERIFY(renderJob.Init(cRenderJob::still, config));
	QVERIFY2(renderJob.Execute(), "render of a scene without objects failed.");
	QCOMPARE(fullyRendered.count(), 1);
}

void Test::randomLightsDistributionShape() const
{
	// shapes of the volume where random lights are placed (issue #941)
	using shape = cLights::enumRandomLightsDistributionShape;
	const int count = 5000;

	// cube: the same three random numbers per light as before the shapes were added
	{
		cRandom random;
		cRandom reference;
		random.Initialize(1234);
		reference.Initialize(1234);
		for (int i = 0; i < count; i++)
		{
			const CVector3 point = cLights::RandomPointInDistributionVolume(random, shape::cube, 0.25);
			const double x = reference.DoubleRandom(-1.0, 1.0);
			const double y = reference.DoubleRandom(-1.0, 1.0);
			const double z = reference.DoubleRandom(-1.0, 1.0);
			QCOMPARE(point.x, x);
			QCOMPARE(point.y, y);
			QCOMPARE(point.z, z);
		}
	}

	// other shapes: every point inside the volume, and the points fill it
	struct sShapeCase
	{
		shape volumeShape;
		double minorRadius;
		CVector3 extent; // half size of the bounding box of the volume
	};
	const sShapeCase cases[] = {{shape::sphere, 0.25, CVector3(1.0, 1.0, 1.0)},
		{shape::cylinder, 0.25, CVector3(1.0, 1.0, 1.0)},
		{shape::torus, 0.25, CVector3(1.25, 1.25, 0.25)},
		{shape::torus, 0.05, CVector3(1.05, 1.05, 0.05)}};

	for (const sShapeCase &shapeCase : cases)
	{
		cRandom random;
		random.Initialize(1234);
		CVector3 sum(0.0, 0.0, 0.0);
		CVector3 maxAbs(0.0, 0.0, 0.0);
		double maxRadius = 0.0;
		double minRadius = 1e10;
		for (int i = 0; i < count; i++)
		{
			const CVector3 p = cLights::RandomPointInDistributionVolume(
				random, shapeCase.volumeShape, shapeCase.minorRadius);
			const double radiusXY = sqrt(p.x * p.x + p.y * p.y);
			bool inside = false;
			switch (shapeCase.volumeShape)
			{
				case shape::sphere: inside = p.Length() <= 1.0; break;
				case shape::cylinder: inside = radiusXY <= 1.0 && fabs(p.z) <= 1.0; break;
				case shape::torus:
					inside = (radiusXY - 1.0) * (radiusXY - 1.0) + p.z * p.z
									 <= shapeCase.minorRadius * shapeCase.minorRadius;
					break;
				default: break;
			}
			QVERIFY2(inside, qPrintable(QString("shape %1: point %2 %3 %4 outside the volume")
													 .arg(int(shapeCase.volumeShape))
													 .arg(p.x)
													 .arg(p.y)
													 .arg(p.z)));
			sum += p;
			maxAbs =
				CVector3(qMax(maxAbs.x, fabs(p.x)), qMax(maxAbs.y, fabs(p.y)), qMax(maxAbs.z, fabs(p.z)));
			maxRadius = qMax(maxRadius, p.Length());
			minRadius = qMin(minRadius, p.Length());
		}
		// centred, and reaching close to the bounding box on every axis
		QVERIFY((sum / count).Length() < 0.05);
		QVERIFY(maxAbs.x > 0.9 * shapeCase.extent.x);
		QVERIFY(maxAbs.y > 0.9 * shapeCase.extent.y);
		QVERIFY(maxAbs.z > 0.9 * shapeCase.extent.z);
		if (shapeCase.volumeShape == shape::torus)
			QVERIFY(minRadius >= 1.0 - shapeCase.minorRadius); // nothing in the hole
		else
			QVERIFY(minRadius < 0.2); // points close to the centre as well
		QVERIFY(maxRadius > 0.9);
	}
}

void Test::testImageSaveWrapper() const
{
	if (IsBenchmarking())
	{
		QBENCHMARK_ONCE
		{
			renderImageSave();
		}
	}
	else
	{
		renderImageSave();
	}
}

void Test::renderImageSave() const
{
	// this renders an example file in an "usual" resolution of 100x100 px
	// and benchmarks the runtime, then saves each image type
	const QString simpleExampleFileName =
		QDir::toNativeSeparators(systemDirectories.sharedDir + QDir::separator() + "examples"
														 + QDir::separator() + "mandelbulb001.fract");

	std::shared_ptr<cParameterContainer> testPar(new cParameterContainer());
	std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer());
	std::shared_ptr<cAnimationFrames> testAnimFrames(new cAnimationFrames());
	std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());

	testPar->SetContainerName("main");
	InitParams(testPar);
	testPar->Set("normal_enabled", true);
	/****************** TEMPORARY CODE FOR MATERIALS *******************/

	InitMaterialParams(1, testPar);

	/*******************************************************************/
	for (int i = 0; i < testParFractal->size(); i++)
	{
		testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(testParFractal->at(i));
	}
	bool stopRequest = false;
	std::shared_ptr<cImage> image(
		new cImage(testPar->Get<int>("image_width"), testPar->Get<int>("image_height")));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();

	cSettings parSettings(cSettings::formatFullText);
	parSettings.BeQuiet(true);
	parSettings.LoadFromFile(simpleExampleFileName);
	parSettings.Decode(testPar, testParFractal, testAnimFrames, testKeyframes);
	testPar->Set("image_width", IsBenchmarking() ? 20 * difficulty : 100);
	testPar->Set("image_height", IsBenchmarking() ? 20 * difficulty : 100);

	std::unique_ptr<cRenderJob> renderJob(
		new cRenderJob(testPar, testParFractal, image, 1, &stopRequest));
	renderJob->Init(cRenderJob::still, config);

	if (IsBenchmarking())
		renderJob->Execute();
	else
		QVERIFY2(renderJob->Execute(), "example render failed.");

	QList<ImageFileSave::enumImageFileType> fileTypes = {
		ImageFileSave::IMAGE_FILE_TYPE_PNG, ImageFileSave::IMAGE_FILE_TYPE_JPG};
#ifdef USE_TIFF
	fileTypes.append(ImageFileSave::IMAGE_FILE_TYPE_TIFF);
#endif /* USE_TIFF */
#ifdef USE_EXR
	fileTypes.append(ImageFileSave::IMAGE_FILE_TYPE_EXR);
#endif /* USE_EXR */
#ifdef USE_JXL
	fileTypes.append(ImageFileSave::IMAGE_FILE_TYPE_JXL);
#endif /* USE_JXL */
	fileTypes.append(ImageFileSave::IMAGE_FILE_TYPE_HDR);

	QStringList imageChannelNames = ImageFileSave::ImageChannelNames();
	for (auto fileType : fileTypes)
	{
		for (int appendAlphaIndex = 0; appendAlphaIndex < 2; appendAlphaIndex++)
		{
			bool isPngOrTiff = fileType == ImageFileSave::IMAGE_FILE_TYPE_PNG;
#ifdef USE_EXR
			isPngOrTiff = isPngOrTiff || fileType == ImageFileSave::IMAGE_FILE_TYPE_TIFF;
#endif /* USE_EXR */
#ifdef USE_JXL
			isPngOrTiff = isPngOrTiff || fileType == ImageFileSave::IMAGE_FILE_TYPE_JXL;
#endif																										 /* USE_JXL */
			if (appendAlphaIndex == 1 && !isPngOrTiff) continue; // ignore this test
			gPar->Set("append_alpha_png", appendAlphaIndex == 1 ? true : false);
			gPar->Set("append_alpha_jxl", appendAlphaIndex == 1 ? true : false);

			int combinationContentTypes = 2 * 2 * 2 * 2; // foreach content type enabled or not flags
			int combinationQualityTypes =
				3 * 3 * 3 * 3; // foreach content type the possible quality types (8, 16, 32bit)

			for (int c = 0; c < combinationContentTypes * combinationQualityTypes; c++)
			{
				int contentTypeIndex = c / combinationQualityTypes;
				int qualityTypeIndex = c % combinationContentTypes;
				bool skipPermutation = false;
				bool anyEnabled = false;
				QString filenameChannels = "";
				for (int content = 0; content < imageChannelNames.size(); content++)
				{
					QString imageChannelName = imageChannelNames[content];
					bool enabled = (1 << content) & contentTypeIndex;
					int qualityType = (qualityTypeIndex / (int)pow(3, content)) % 3;
					ImageFileSave::enumImageChannelQualityType qualityTypeValue =
						qualityType == 0 ? ImageFileSave::IMAGE_CHANNEL_QUALITY_8
														 : (qualityType == 1 ? ImageFileSave::IMAGE_CHANNEL_QUALITY_16
																								 : ImageFileSave::IMAGE_CHANNEL_QUALITY_32);
					QString qualityString = qualityType == 0 ? "8" : (qualityType == 1 ? "16" : "32");

					if (!enabled && qualityType != 0)
					{
						skipPermutation = true;
						break;
					}
					if (enabled)
					{
						if ((imageChannelName == "zbuffer" && fileType == ImageFileSave::IMAGE_FILE_TYPE_JPG)
								|| (qualityTypeValue == ImageFileSave::IMAGE_CHANNEL_QUALITY_8
										&& fileType == ImageFileSave::IMAGE_FILE_TYPE_EXR)
								|| (qualityTypeValue == ImageFileSave::IMAGE_CHANNEL_QUALITY_32
										&& fileType == ImageFileSave::IMAGE_FILE_TYPE_PNG)
								|| (qualityTypeValue != ImageFileSave::IMAGE_CHANNEL_QUALITY_8
										&& fileType == ImageFileSave::IMAGE_FILE_TYPE_JPG))
						{
							// jpg cannot save zbuffer, jpg can only save 8bit
							// exr cannot save 8 bit
							// png cannot save 32 bit
							skipPermutation = true;
							break;
						}
					}

					if (enabled) filenameChannels += imageChannelName + "-" + qualityString + " ";
					anyEnabled = anyEnabled || enabled;
					gPar->Set(imageChannelName + "_enabled", enabled);
					gPar->Set(imageChannelName + "_quality", (int)qualityTypeValue);
				}
				if (skipPermutation) continue;
				if (!anyEnabled) continue; // no image channels selected

				QString folderName = testFolder() + QDir::separator();
				folderName += ImageFileSave::ImageFileExtension(fileType) + " ";
				folderName += (appendAlphaIndex ? QString("[+alpha] ") : QString(""));
				folderName += filenameChannels;
				CreateFolder(folderName);
				SaveImage(folderName + QDir::separator() + "out", fileType, image, nullptr);
			}
		}
	}
}

void Test::audioBufferToMono() const
{
	// cAudioTrack reads QAudioDecoder buffers in whatever format the decoder delivers
	if (IsBenchmarking()) return;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	QSKIP("needs Qt 6 sample formats");
#else
	auto makeBuffer = [](QAudioFormat::SampleFormat sampleFormat, int channels, const auto &values)
	{
		QAudioFormat format;
		format.setSampleFormat(sampleFormat);
		format.setChannelCount(channels);
		format.setSampleRate(48000);
		const QByteArray data(
			reinterpret_cast<const char *>(values.data()), int(values.size() * sizeof(values[0])));
		return QAudioBuffer(data, format);
	};

	// two frames per buffer, expected mono values 0.5 and -0.25
	const std::vector<float> expected = {0.5f, -0.25f};
	const std::vector<qint16> int16Stereo = {16384, 16384, 0, -16384};
	const std::vector<float> floatStereo = {1.0f, 0.0f, -0.25f, -0.25f};
	const std::vector<quint8> uint8Mono = {192, 96};
	const std::vector<qint32> int32Mono = {1073741824, -536870912};
	const std::vector<QAudioBuffer> buffers = {makeBuffer(QAudioFormat::Int16, 2, int16Stereo),
		makeBuffer(QAudioFormat::Float, 2, floatStereo), makeBuffer(QAudioFormat::UInt8, 1, uint8Mono),
		makeBuffer(QAudioFormat::Int32, 1, int32Mono)};

	std::vector<float> samples;
	for (const QAudioBuffer &buffer : buffers)
	{
		cAudioTrack::AppendMonoSamples(buffer, samples);
	}
	QCOMPARE(samples.size(), buffers.size() * expected.size());
	for (size_t i = 0; i < samples.size(); i++)
	{
		QVERIFY2(qAbs(samples[i] - expected[i % expected.size()]) < 1e-3f,
			qPrintable(QString("sample %1 is %2").arg(i).arg(samples[i])));
	}
#endif
}

void Test::regressionScenesWrapper() const
{
	if (IsBenchmarking()) return; // comparing renders is not a benchmark
	regressionScenes();
}

void Test::regressionScenes() const
{
	// this renders the regression scenes and checks that every image is a valid render.
	// To compare them with the renders of another build use --regression-render
	// and --regression-compare
	const QList<sRegressionScene> scenes = cRegressionTest::CoreScenes();
	for (const sRegressionScene &scene : scenes)
	{
		WriteLogCout("regression scene: " + scene.name + "\n", 1);
		QImage image;
		QString error;
		const bool rendered = cRegressionTest::RenderScene(scene, &image, &error);
		QVERIFY2(rendered, qPrintable(QString("regression scene %1: %2").arg(scene.name, error)));

		const sImageValidity validity = imageComparison::Validate(image, scene.fillsFrame);
		QVERIFY2(validity.valid,
			qPrintable(
				QString("regression scene %1 is not a valid render: %2").arg(scene.name, validity.reason)));

		image.save(testFolder() + QDir::separator() + scene.name + ".png", "PNG");
	}
}

void Test::netRenderCacheCleanup() const
{
	// NetRender cache files not used for more than one hour are deleted (issue #766)
	QString dir = testFolder() + QDir::separator() + "netrender_cache_cleanup";
	QDir(dir).removeRecursively();
	QVERIFY(QDir().mkpath(dir));
	QString oldFile = dir + QDir::separator() + "old.png";
	QString newFile = dir + QDir::separator() + "new.png";
	QString reusedFile = dir + QDir::separator() + "reused.png";
	for (const QString &name : {oldFile, newFile, reusedFile})
	{
		QFile file(name);
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("data");
		file.close();
	}
	QDateTime twoHoursAgo = QDateTime::currentDateTime().addSecs(-7200);
	for (const QString &name : {oldFile, reusedFile})
	{
		QFile file(name);
		QVERIFY(file.open(QIODevice::ReadWrite));
		QVERIFY(file.setFileTime(twoHoursAgo, QFileDevice::FileModificationTime));
		file.close();
	}

	// reusing a cached file marks it as recently used
	MarkFileAsUsed(reusedFile);
	QVERIFY(QFileInfo(reusedFile).lastModified() > QDateTime::currentDateTime().addSecs(-60));

	QCOMPARE(DeleteFilesNotUsedFor(dir, 3600), 1);
	QVERIFY(!QFile::exists(oldFile));
	QVERIFY(QFile::exists(newFile));
	QVERIFY(QFile::exists(reusedFile));
	QCOMPARE(DeleteFilesNotUsedFor(dir, 3600), 0);
	QDir(dir).removeRecursively();
}

void Test::beatDetection() const
{
	if (IsBenchmarking()) return;
	// bass drum at the first beat of every bar, snare drum at the others, quieter hi-hat between the
	// beats and some noise (issue #629)
	const int sampleRate = 22050;
	const double lengthInSeconds = 40.0;
	struct sCase
	{
		double bpmAtStart;
		double bpmAtEnd;
		double firstBeat;
		int beatsPerBar;
		double pauseFrom; // there is no sound in the pause
		double pauseTo;
	};
	for (const sCase &testCase :
		{sCase{145.0, 145.0, 0.31, 4, 0.0, 0.0}, sCase{90.0, 90.0, 0.1, 3, 0.0, 0.0},
			sCase{85.0, 135.0, 0.2, 4, 0.0, 0.0}, sCase{120.0, 120.0, 0.25, 4, 16.0, 24.0}})
	{
		std::vector<float> samples(size_t(sampleRate * lengthInSeconds));
		unsigned int random = 1;
		auto noise = [&random]()
		{
			random = random * 1103515245u + 12345u;
			return float((random >> 16) & 0x7fff) / 16384.0f - 1.0f;
		};
		auto inPause = [&testCase](double time)
		{ return time >= testCase.pauseFrom && time < testCase.pauseTo; };
		for (size_t i = 0; i < samples.size(); i++)
		{
			if (!inPause(double(i) / sampleRate)) samples[i] = 0.01f * noise();
		}
		auto addSound = [&](double time, bool bass, double volume, double decay)
		{
			if (inPause(time)) return;
			const size_t start = size_t(time * sampleRate);
			for (size_t i = 0; i < size_t(sampleRate / 7) && start + i < samples.size(); i++)
			{
				const double t = double(i) / sampleRate;
				samples[start + i] +=
					float(volume * exp(-decay * t) * (bass ? sin(2.0 * M_PI * 60.0 * t) : double(noise())));
			}
		};
		std::vector<double> expected;
		std::vector<double> expectedBars;
		double time = testCase.firstBeat;
		for (int beat = 0; time < lengthInSeconds - 0.3; beat++)
		{
			const double period =
				60.0
				/ (testCase.bpmAtStart
					 + (testCase.bpmAtEnd - testCase.bpmAtStart) * time / lengthInSeconds);
			const bool firstOfBar = beat % testCase.beatsPerBar == 0;
			addSound(time, firstOfBar, firstOfBar ? 0.8 : 0.4, firstOfBar ? 25.0 : 30.0);
			addSound(time + period / 2.0, false, 0.1, 90.0);
			if (!inPause(time)) expected.push_back(time);
			if (!inPause(time) && firstOfBar) expectedBars.push_back(time);
			time += period;
		}

		const sBeats beats = DetectBeats(samples, sampleRate);
		std::vector<double> bars;
		for (size_t i = 0; i < beats.times.size(); i++)
		{
			if (beats.positionInBar[i] == 0) bars.push_back(beats.times[i]);
		}
		// number of times which have a partner closer than 30 ms
		auto matches = [](const std::vector<double> &times, const std::vector<double> &partners)
		{
			int count = 0;
			for (double a : times)
			{
				count += std::any_of(
					partners.begin(), partners.end(), [a](double b) { return qAbs(a - b) < 0.03; });
			}
			return count;
		};
		const QString name = QString("%1-%2 bpm: ").arg(testCase.bpmAtStart).arg(testCase.bpmAtEnd);
		QVERIFY2(matches(expected, beats.times) >= int(expected.size()) - 1
							 && matches(beats.times, expected) >= int(beats.times.size()) - 2,
			qPrintable(name
								 + QString("%1 of %2 beats found, %3 detected")
									 .arg(matches(expected, beats.times))
									 .arg(expected.size())
									 .arg(beats.times.size())));
		QCOMPARE(beats.beatsPerBar, testCase.beatsPerBar);
		QVERIFY2(matches(expectedBars, bars) >= int(expectedBars.size()) - 1
							 && matches(bars, expectedBars) >= int(bars.size()) - 2,
			qPrintable(name + "wrong first beats of the bars"));

		const sConstantTempo tempo = FitConstantTempo(beats);
		if (testCase.bpmAtStart == testCase.bpmAtEnd)
		{
			QVERIFY2(qAbs(tempo.bpm - testCase.bpmAtStart) < 0.1
								 && qAbs(tempo.firstBeat - testCase.firstBeat) < 0.02 && tempo.accuracy > 0.9,
				qPrintable(name + QString("%1 bpm, %2 s").arg(tempo.bpm).arg(tempo.firstBeat)));
		}
		else
		{
			QVERIFY(tempo.accuracy < 0.8);
		}
	}

	// Bass drum at every third sixteenth note, so the accents repeat with 4/3 of the tempo. The snare
	// drum is at the beats 2 and 4, and the hi-hat is quiet.
	{
		const double bpm = 82.0;
		const double firstBar = 0.2;
		const double sixteenth = 60.0 / bpm / 4.0;
		const QString bassDrum = "x..x..x...x..x..";
		std::vector<float> samples(size_t(sampleRate * lengthInSeconds));
		unsigned int random = 1;
		auto noise = [&random]()
		{
			random = random * 1103515245u + 12345u;
			return float((random >> 16) & 0x7fff) / 16384.0f - 1.0f;
		};
		for (float &sample : samples)
			sample = 0.01f * noise();
		auto addSound = [&](double time, bool bass, double volume, double decay)
		{
			const size_t start = size_t(time * sampleRate);
			for (size_t i = 0; i < size_t(sampleRate / 7) && start + i < samples.size(); i++)
			{
				const double t = double(i) / sampleRate;
				samples[start + i] +=
					float(volume * exp(-decay * t) * (bass ? sin(2.0 * M_PI * 60.0 * t) : double(noise())));
			}
		};
		int numberOfBars = 0;
		for (int i = 0; firstBar + i * sixteenth < lengthInSeconds - 0.3; i++)
		{
			const double time = firstBar + i * sixteenth;
			const int position = i % 16;
			if (bassDrum[position] == 'x') addSound(time, true, position == 0 ? 0.8 : 0.6, 25.0);
			if (position == 4 || position == 12) addSound(time, false, 0.3, 30.0);
			if (position % 2 == 0) addSound(time, false, 0.05, 90.0);
			if (position == 0) numberOfBars++;
		}
		const sBeats beats = DetectBeats(samples, sampleRate);
		const sConstantTempo tempo = FitConstantTempo(beats);
		QVERIFY2(qAbs(tempo.bpm - bpm) < 0.1 && qAbs(tempo.firstBeat - firstBar) < 0.02,
			qPrintable(QString("syncopated: %1 bpm, %2 s").arg(tempo.bpm).arg(tempo.firstBeat)));
		int barsFound = 0;
		for (size_t i = 0; i < beats.times.size(); i++)
		{
			const double bar = (beats.times[i] - firstBar) / (16.0 * sixteenth);
			if (beats.positionInBar[i] == 0 && qAbs(bar - round(bar)) < 0.01) barsFound++;
		}
		QVERIFY2(barsFound >= numberOfBars - 1,
			qPrintable(QString("syncopated: %1 of %2 bars").arg(barsFound).arg(numberOfBars)));
	}

	// silence, noise and very short tracks have no beats
	std::vector<float> noise(size_t(sampleRate) * 20);
	unsigned int random = 1;
	for (float &sample : noise)
	{
		random = random * 1103515245u + 12345u;
		sample = float((random >> 16) & 0x7fff) / 32768.0f - 0.5f;
	}
	QVERIFY(DetectBeats(noise, sampleRate).times.empty());
	QVERIFY(DetectBeats(std::vector<float>(size_t(sampleRate) * 10, 0.0f), sampleRate).times.empty());
	QVERIFY(DetectBeats(std::vector<float>(100, 0.5f), sampleRate).times.empty());
	QVERIFY(DetectBeats(std::vector<float>(), sampleRate).times.empty());

	// the end of a long recording with a high sample rate, more than 2^31 / 100 samples
	const int highRate = 96000;
	std::vector<float> longTrack(size_t(highRate) * 240, 0.0f);
	for (int beat = 0; beat < 480; beat++)
	{
		for (int i = 0; i < highRate / 20; i++)
			longTrack[size_t(beat) * highRate / 2 + i] =
				float(0.8 * exp(-25.0 * i / highRate) * sin(2.0 * M_PI * 60.0 * i / highRate));
	}
	const sBeats longBeats = DetectBeats(longTrack, highRate);
	const auto lateBeats = std::count_if(longBeats.times.begin(), longBeats.times.end(),
		[](double time) { return time > 225.0 && qAbs(time * 2.0 - round(time * 2.0)) < 0.06; });
	QVERIFY2(lateBeats >= 27, qPrintable(QString("%1 beats after 225 s").arg(lateBeats)));
}

void Test::audioSync() const
{
	if (IsBenchmarking()) return;
	auto near = [](double a, double b) { return qAbs(a - b) < 1e-4; };

	sBeats beats;
	beats.beatsPerBar = 4;
	beats.bpm = 120.0;
	for (int i = 0; i < 9; i++)
	{
		beats.times.push_back(0.5 + 0.5 * i);
		beats.positionInBar.push_back((i + 3) % 4); // the bars start at 1.0 and 3.0 seconds
	}

	// selection of the beats
	sAudioSyncSettings settings;
	settings.useBeats = true;
	QCOMPARE(SelectBeats(settings, beats, 5.0).size(), size_t(9));
	settings.firstBeatsOfBars = true;
	QCOMPARE(SelectBeats(settings, beats, 5.0), std::vector<double>({1.0, 3.0}));
	settings.beatLevel = sAudioSyncSettings::halfTempo;
	QCOMPARE(SelectBeats(settings, beats, 5.0), std::vector<double>({1.0, 3.0}));
	settings.firstBeatsOfBars = false;
	QCOMPARE(SelectBeats(settings, beats, 5.0), std::vector<double>({1.0, 2.0, 3.0, 4.0}));
	settings.beatLevel = sAudioSyncSettings::doubleTempo;
	QCOMPARE(SelectBeats(settings, beats, 5.0).size(), size_t(17));
	settings.beatSource = sAudioSyncSettings::constantTempo;
	settings.bpm = 60.0;
	settings.firstBeat = -1.5;
	settings.everyNthBeat = 2;
	QCOMPARE(SelectBeats(settings, beats, 5.0), std::vector<double>({0.5, 2.5, 4.5}));

	// a beat without release is one frame long
	const std::vector<float> impulses = BeatCurve(settings, {0.5, 2.5}, 100, 25.0);
	QCOMPARE(std::count(impulses.begin(), impulses.end(), 1.0f), std::ptrdiff_t(2));
	QCOMPARE(std::count(impulses.begin(), impulses.end(), 0.0f), std::ptrdiff_t(98));
	QCOMPARE(impulses[13], 1.0f);

	// attack and release have the same times with every frame rate
	settings.useMotion = true;
	settings.attack = 0.1;
	settings.release = 0.4;
	const std::vector<float> slow = BeatCurve(settings, {1.0}, 50, 10.0);
	const std::vector<float> fast = BeatCurve(settings, {1.0}, 200, 40.0);
	QVERIFY(near(slow[10], 1.0) && near(slow[9], exp(-1.0)) && near(slow[14], exp(-1.0)));
	for (int i = 0; i < 50; i++)
		QVERIFY(near(slow[i], fast[4 * i]));

	// beats exactly at the start of frames, their times have rounding errors: 3 * 0.4 > 36 / 30.0
	sAudioSyncSettings exact;
	exact.useBeats = true;
	exact.useMotion = true;
	exact.beatSource = sAudioSyncSettings::constantTempo;
	exact.bpm = 150.0;
	exact.release = 0.04;
	const std::vector<float> exactCurve =
		BeatCurve(exact, SelectBeats(exact, sBeats(), 60.0), 1800, 30.0);
	for (int i = 0; i < 1800; i++)
	{
		const double expected = exp(-(i % 12) / 30.0 / 0.04);
		QVERIFY2(near(exactCurve[i], expected),
			qPrintable(QString("frame %1: %2, expected %3").arg(i).arg(exactCurve[i]).arg(expected)));
	}

	settings.beatShape = sAudioSyncSettings::beatSwing;
	const std::vector<float> swing = BeatCurve(settings, {1.0, 2.0, 3.0, 8.0}, 90, 10.0);
	QVERIFY(near(swing[10], 1.0) && near(swing[15], 0.0) && near(swing[12], swing[18]));
	// no jump at the start and nothing in the pause
	QVERIFY(near(swing[4], 0.0) && near(swing[8], swing[12]));
	QVERIFY(near(swing[36], 0.0) && near(swing[50], 0.0) && near(swing[74], 0.0));

	std::vector<float> level(21, 0.0f);
	level[10] = 1.0f;
	ApplyAttackAndRelease(level, 10.0, 0.1, 0.4);
	QVERIFY(near(level[10], 1.0) && near(level[9], exp(-1.0)) && near(level[14], exp(-1.0)));

	// quiet and loud parts give the same motion, silence stays silent
	std::vector<float> music(6000, 0.0f);
	for (int i = 0; i < 4000; i++)
		music[i] = (i < 2000 ? 0.1f : 1.0f) * float(0.5 + 0.5 * sin(0.3 * i));
	MakeLevelRelative(music, 30.0);
	const float quietPeak = *std::max_element(music.begin() + 500, music.begin() + 1500);
	const float loudPeak = *std::max_element(music.begin() + 2500, music.begin() + 3500);
	QVERIFY(quietPeak > 0.8f && loudPeak > 0.9f && loudPeak <= 1.0f);
	QCOMPARE(music[5000], 0.0f);

	// one second with the value 1 gives 1
	std::vector<float> constant(60, 1.0f);
	Accumulate(constant, 30.0);
	QVERIFY(near(constant[29], 1.0) && near(constant[59], 2.0));

#ifdef USE_SNDFILE
	// tracks around the length of one FFT window (2048 samples)
	for (const int samples : {1, 2000, 2048, 2049, 4000})
	{
		QByteArray wave;
		QDataStream stream(&wave, QIODevice::WriteOnly);
		stream.setByteOrder(QDataStream::LittleEndian);
		stream.writeRawData("RIFF", 4);
		stream << quint32(36 + samples * 2);
		stream.writeRawData("WAVEfmt ", 8);
		stream << quint32(16) << quint16(1) << quint16(1) << quint32(44100) << quint32(88200)
					 << quint16(2) << quint16(16);
		stream.writeRawData("data", 4);
		stream << quint32(samples * 2);
		for (int i = 0; i < samples; i++)
			stream << qint16(10000.0 * sin(0.1 * i));
		const QString fileName = testFolder() + QDir::separator() + QString("short%1.wav").arg(samples);
		QFile file(fileName);
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(wave);
		file.close();

		cAudioTrack track;
		track.LoadAudio(fileName);
		QVERIFY(track.isLoaded());
		track.setFramesPerSecond(30.0);
		track.calculateFFT();
		track.calculateAnimation(700.0, 200.0, false);
		track.getFFTSample(0);
		QCOMPARE(track.getNumberOfFrames(), samples * 30 / 44100);
		if (track.getNumberOfFrames() > 0) QCOMPARE(track.getAnimation(0) > 0.0f, samples > 2048);
	}
#endif
}

void Test::animatedFileName() const
{
	// an animated texture (file name with %) loops over the sequence of files which exists,
	// also when the numbers don't start at 0 (issue #830)
	const QString folder = testFolder() + QDir::separator() + "animatedTexture";
	CreateFolder(folder);
	for (int i = 1; i <= 3; i++)
	{
		QFile file(folder + QDir::separator() + QString("tex%1.png").arg(i, 4, 10, QChar('0')));
		QVERIFY(file.open(QIODevice::WriteOnly));
	}
	// a file which matches the pattern but has no number
	QFile otherFile(folder + QDir::separator() + "texabcd.png");
	QVERIFY(otherFile.open(QIODevice::WriteOnly));
	otherFile.close();

	const QString pattern = folder + QDir::separator() + "tex%%%%.png";
	const int expected[] = {3, 1, 2, 3, 1, 2, 3, 1};
	for (int frame = 0; frame < 8; frame++)
	{
		const QString expectedName =
			folder + QDir::separator() + QString("tex%1.png").arg(expected[frame], 4, 10, QChar('0'));
		QCOMPARE(AnimatedFileName(pattern, frame), expectedName);
	}

	// a sequence which starts at 0 keeps its numbering
	QFile zeroFile(folder + QDir::separator() + "tex0000.png");
	QVERIFY(zeroFile.open(QIODevice::WriteOnly));
	zeroFile.close();
	QCOMPARE(AnimatedFileName(pattern, 0), folder + QDir::separator() + "tex0000.png");
	QCOMPARE(AnimatedFileName(pattern, 5), folder + QDir::separator() + "tex0001.png");

	// a sequence which doesn't exist keeps the frame number
	QCOMPARE(AnimatedFileName(folder + QDir::separator() + "none%%.png", 7),
		folder + QDir::separator() + "none07.png");
}

void Test::numberLocale() const
{
	// when the decimal point is the same as the group separator (possible with user overrides in
	// Windows regional settings) the standard number format of the same language is used (issue #976)
	const QLocale german(QLocale::German, QLocale::Germany);
	QCOMPARE(UnambiguousNumberLocale(german, ",", "."), german);
	const QLocale fallback = UnambiguousNumberLocale(german, ".", ".");
	QVERIFY(fallback.decimalPoint() != fallback.groupSeparator());
	QCOMPARE(fallback.language(), QLocale::German);

	// numbers are parsed back to the same values in every locale
	struct sRestoreDefaultLocale
	{
		QLocale locale;
		~sRestoreDefaultLocale() { QLocale::setDefault(locale); }
	} restoreDefaultLocale;
	const double values[] = {0.5, -1234567.875, 1e-15, 3.14159265358979, 12345678901234.0};
	for (QLocale locale : {QLocale::c(), german, QLocale(QLocale::French, QLocale::France),
				 QLocale(QLocale::English, QLocale::UnitedStates)})
	{
		locale.setNumberOptions(QLocale::OmitGroupSeparator);
		QLocale::setDefault(locale);
		for (double value : values)
		{
			cMultiVal written;
			written.Store(value);
			QString text;
			written.Get(text);
			cMultiVal parsed;
			parsed.Store(0.0);
			parsed.Store(text);
			double parsedValue;
			parsed.Get(parsedValue);
			QVERIFY2(parsedValue == value,
				qPrintable(QString("%1: %2 parsed as %3").arg(locale.name(), text).arg(parsedValue)));
		}
		cMultiVal writtenVector;
		writtenVector.Store(CVector3(0.25, -1e-15, 1234567.5));
		QString text;
		writtenVector.Get(text);
		cMultiVal parsedVector;
		parsedVector.Store(CVector3());
		parsedVector.Store(text);
		CVector3 vector;
		parsedVector.Get(vector);
		QVERIFY2(vector == CVector3(0.25, -1e-15, 1234567.5),
			qPrintable(QString("%1: %2 parsed wrong").arg(locale.name(), text)));
	}
}

void Test::ensureFileExtension() const
{
	// the mesh export adds .ply when the file name has no such extension (issue #906)
	QCOMPARE(EnsureFileExtension("mesh", "ply"), QString("mesh.ply"));
	QCOMPARE(EnsureFileExtension("mesh.ply", "ply"), QString("mesh.ply"));
	QCOMPARE(EnsureFileExtension("mesh.PLY", "ply"), QString("mesh.PLY"));
	QCOMPARE(EnsureFileExtension("mesh.", "ply"), QString("mesh.ply"));
	QCOMPARE(EnsureFileExtension("mesh.v2", "ply"), QString("mesh.v2.ply"));
	QCOMPARE(EnsureFileExtension("my.ply.d/mesh", "ply"), QString("my.ply.d/mesh.ply"));
	QCOMPARE(EnsureFileExtension("mesh_ply", "ply"), QString("mesh_ply.ply"));
	QCOMPARE(EnsureFileExtension("", "ply"), QString(""));
}

void Test::customFormulaKleinianBailout() const
{
#ifndef USE_OPENCL
	QSKIP("Custom formulas need OpenCL.");
#endif
	// the selected DE function belongs to a custom formula when it is the only one (issue #1193)
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	par->SetContainerName("main");
	InitParams(par);
	par->Set("delta_DE_function", int(fractal::pseudoKleinianDEFunction));
	std::shared_ptr<cFractalContainer> parFractal(new cFractalContainer());
	parFractal->ensureCapacity(2);
	for (int i = 0; i < 2; i++)
	{
		parFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(parFractal->at(i));
	}
	parFractal->at(0)->Set("formula", int(fractal::custom));
	for (int i = 1; i <= 3; i++)
	{
		InitNodeParams(i, par);
		// the default is a fractal with the id 1 for every node
		par->Set(QString("node_000%1_definition").arg(i), QString());
	}
	const QString node("node %1,%1,%2,%3,%4,%1");

	// second formula of the hybrid (-1: only one formula), is the selected function used
	struct sCase
	{
		bool hybrid;
		int secondFormula;
		bool expected;
	};
	for (const sCase &testCase : {sCase{false, -1, true}, sCase{true, -1, true},
				 sCase{true, int(fractal::none), true}, sCase{true, int(fractal::pseudoKleinian), false}})
	{
		const bool second = testCase.secondFormula >= 0;
		if (second) parFractal->at(1)->Set("formula", testCase.secondFormula);
		par->Set("node_0001_definition", node.arg(1).arg(int(enumNodeType::fractal)).arg(0).arg(1));
		if (testCase.hybrid)
		{
			par->Set("node_0001_definition", node.arg(1).arg(int(enumNodeType::hybrid)).arg(0).arg(-1));
			par->Set("node_0002_definition", node.arg(2).arg(int(enumNodeType::fractal)).arg(1).arg(1));
		}
		if (second)
			par->Set("node_0003_definition", node.arg(3).arg(int(enumNodeType::fractal)).arg(1).arg(2));

		cObjectsTree tree;
		tree.CreateNodeDataFromParameters(par);
		std::vector<cObjectsTree::sNodeDataForRendering> nodes = tree.GetNodeDataListForRendering();
		cHybridFractalSequences sequences;
		sequences.CreateSequences(par, parFractal, nodes);
		QCOMPARE(sequences.GetNumberOfSequences(), 1);
		const cHybridFractalSequences::sSequence *sequence = sequences.GetSequence(0);
		QCOMPARE(sequence->isHybrid, testCase.hybrid);
		QCOMPARE(int(sequence->fractData.size()), second ? 2 : 1);
		QCOMPARE(sequence->fractData[0].useAdditionalBailoutCond, testCase.expected);
	}
}

void Test::animatedTextureFrames() const
{
	// speed of animated textures (issue #704): 1.0 keeps the animation frame number, with or
	// without blending
	for (int frame = 0; frame < 1000; frame++)
	{
		for (bool blend : {false, true})
		{
			const sAnimatedTextureFrames frames = AnimatedTextureFrames(frame, 1.0, blend);
			QCOMPARE(frames.first, frame);
			QCOMPARE(frames.second, frame);
			QCOMPARE(frames.weight, 0.0);
		}
	}

	// without blending: clean integer steps
	const int half[] = {0, 0, 1, 1, 2, 2, 3, 3};
	for (int frame = 0; frame < 8; frame++)
	{
		const sAnimatedTextureFrames frames = AnimatedTextureFrames(frame, 0.5, false);
		QCOMPARE(frames.first, half[frame]);
		QCOMPARE(frames.second, half[frame]);
		QCOMPARE(frames.weight, 0.0);
	}
	QCOMPARE(AnimatedTextureFrames(3, 2.0, false).first, 6);
	QCOMPARE(AnimatedTextureFrames(5, 0.0, false).first, 0);
	QCOMPARE(AnimatedTextureFrames(100, 0.29, false).first, 29);
	QCOMPARE(AnimatedTextureFrames(9, 0.1, false).first, 0);
	QCOMPARE(AnimatedTextureFrames(10, 0.1, false).first, 1);

	// with blending: the two neighbouring images, weighted by the fractional position
	for (int frame = 0; frame < 8; frame++)
	{
		const sAnimatedTextureFrames frames = AnimatedTextureFrames(frame, 0.5, true);
		QCOMPARE(frames.first, half[frame]);
		if (frame % 2 == 0)
		{
			QCOMPARE(frames.second, frames.first);
			QCOMPARE(frames.weight, 0.0);
		}
		else
		{
			QCOMPARE(frames.second, frames.first + 1);
			QCOMPARE(frames.weight, 0.5);
		}
	}
	sAnimatedTextureFrames frames = AnimatedTextureFrames(9, 0.25, true);
	QCOMPARE(frames.first, 2);
	QCOMPARE(frames.second, 3);
	QCOMPARE(frames.weight, 0.25);
	frames = AnimatedTextureFrames(100, 0.29, true); // 28.999... is image 29, not a blend
	QCOMPARE(frames.first, 29);
	QCOMPARE(frames.weight, 0.0);
	frames = AnimatedTextureFrames(5, 0.0, true);
	QCOMPARE(frames.first, 0);
	QCOMPARE(frames.weight, 0.0);
}

void Test::textureBlend() const
{
	// blending two images of an animated texture (issue #704)
	QString dir = testFolder() + QDir::separator() + "texture_blend";
	QDir(dir).removeRecursively();
	QVERIFY(QDir().mkpath(dir));
	const QColor colors[] = {QColor(200, 0, 40), QColor(0, 100, 240)};
	for (int i = 0; i < 2; i++)
	{
		QImage image(4, 4, QImage::Format_RGB888);
		image.fill(colors[i]);
		QVERIFY(image.save(dir + QDir::separator() + QString("tex%1.png").arg(i, 4, 10, QChar('0'))));
	}
	const QString pattern = dir + QDir::separator() + "tex%%%%.png";

	cTexture first(pattern, cTexture::useMipmaps, 0, true, false);
	const cTexture second(pattern, cTexture::useMipmaps, 1, true, false);
	QVERIFY(first.IsLoaded());
	QVERIFY(second.IsLoaded());
	const QString firstName = first.GetFileName();

	cTexture blended = first;
	blended.Blend(second, 0.25f, cTexture::useMipmaps);
	QVERIFY(blended.GetFileName() != firstName);
	QVERIFY(blended.GetFileName() != second.GetFileName());
	for (int y = 0; y < 4; y++)
	{
		for (int x = 0; x < 4; x++)
		{
			const sRGBFloat a = first.FastPixel(x, y);
			const sRGBFloat b = second.FastPixel(x, y);
			const sRGBFloat c = blended.FastPixel(x, y);
			QVERIFY(qAbs(c.R - (a.R * 0.75f + b.R * 0.25f)) < 1e-6f);
			QVERIFY(qAbs(c.G - (a.G * 0.75f + b.G * 0.25f)) < 1e-6f);
			QVERIFY(qAbs(c.B - (a.B * 0.75f + b.B * 0.25f)) < 1e-6f);
		}
	}

	// the same image (a texture which is not animated) is not changed
	cTexture same = first;
	same.Blend(first, 0.5f, cTexture::useMipmaps);
	QCOMPARE(same.GetFileName(), firstName);
	QCOMPARE(same.FastPixel(1, 1).R, first.FastPixel(1, 1).R);
}

void Test::schedulerLineNumberBounds() const
{
	// netrender peers exchange raw line numbers (RENDER, DATA and SETUP messages) which end up
	// as indexes of the line arrays of the local scheduler
	cScheduler scheduler(cRegion<int>(0, 0, 320, 240), 1);
	const QList<int> lines = {0, 240, -1, 1000000, 239};

	scheduler.UpdateDoneLines(lines);
	scheduler.MarkReceivedLines(lines);

	QVERIFY(scheduler.IsLineDoneByServer(0));
	QVERIFY(scheduler.IsLineDoneByServer(239));
	QVERIFY(!scheduler.IsLineDoneByServer(1));
	QVERIFY(!scheduler.AllLinesDone());
	QCOMPARE(scheduler.PercentDone(), 2.0 / 240.0);

	// the line a client starts at is the one the server sent it
	scheduler.InitFirstLine(1, 238);
	QVERIFY(!scheduler.ShouldIBreak(1, 238));
	QVERIFY(scheduler.ShouldIBreak(2, 238));

	scheduler.InitFirstLine(1, 240);
	scheduler.InitFirstLine(1, 1000000);
	QVERIFY(!scheduler.ShouldIBreak(1, 238));
	QCOMPARE(scheduler.PercentDone(), 2.0 / 240.0);
}

void Test::colorGradientFromString() const
{
	// Interpolate() and GetColorByIndex() address the gradient as a pair of neighboring colors,
	// so a gradient string which does not yield two of them has to fall back to the default
	// instead of leaving a list those functions read outside of
	const QString incompleteGradients[] = {
		QString(),					// no value
		"0 ",								// the color field is empty
		"0  ffffff",				// the color lands on an even field, so it is read as a position
		"0  ffffff ffffff", // one color only
		"0  0 ffffff",
	};
	for (const QString &value : incompleteGradients)
	{
		cColorGradient gradient;
		gradient.SetColorsFromString(value);
		const QString colorCount =
			QString("gradient \"%1\" has %2 colors").arg(value).arg(gradient.GetNumberOfColors());
		QVERIFY2(gradient.GetNumberOfColors() >= 2, qPrintable(colorCount));
		const sRGB color = gradient.GetColor(0.5f, false);
		QCOMPARE(color.R, 255);
		QCOMPARE(color.G, 255);
		QCOMPARE(color.B, 255);
		const sRGBFloat colorFloat = gradient.GetColorFloat(0.5f, false);
		QVERIFY(colorFloat.R > 0.9f && colorFloat.R <= 1.0f);
	}

	// a gradient as written by GetColorsAsString() keeps every color
	cColorGradient gradient;
	gradient.SetColorsFromString("0 db8f34 4213 183522 8241 74d384 9445 45ac84");
	QCOMPARE(gradient.GetNumberOfColors(), 5); // the first color is repeated at position 1.0
	const sRGB first = gradient.GetColor(0.0f, false);
	QCOMPARE(first.R, 0xdb);
	QCOMPARE(first.G, 0x8f);
	QCOMPARE(first.B, 0x34);
}

void Test::endOfAnimationRange() const
{
	for (const QString name : {"keyframe_last_to_render", "flight_last_to_render"})
	{
		// "all" follows the number of frames
		auto testPar = std::make_shared<cParameterContainer>();
		testPar->SetContainerName("main");
		InitParams(testPar);
		QCOMPARE(testPar->Get<int>(name), 0);
		QCOMPARE(cAnimationFrames::EndOfRange(0, 10), 10);
		QCOMPARE(cAnimationFrames::EndOfRange(0, 12), 12);
		// the default of older versions, still written in settings
		testPar->Set(name, 9999999);
		QCOMPARE(cAnimationFrames::EndOfRange(testPar->Get<int>(name), 10), 10);
	}

	// the entered end is the index of the last rendered frame (inclusive); it stays
	// untouched when the animation gets shorter and longer again, only clamping applies
	QCOMPARE(cAnimationFrames::EndOfRange(8, 10), 9);
	QCOMPARE(cAnimationFrames::EndOfRange(8, 7), 7);
	QCOMPARE(cAnimationFrames::EndOfRange(9, 10), 10);
	// first=0 last=100 in a 101-frame animation renders [0..100]
	QCOMPARE(cAnimationFrames::EndOfRange(100, 101), 101);
	// an end beyond the last frame index is clamped to the whole animation
	QCOMPARE(cAnimationFrames::EndOfRange(150, 101), 101);
}

void Test::distancePointsCsv() const
{
	// the -D points file uses ';' as field separator so the locale decimal separator
	// cannot collide with it; numbers are read with the system locale
	const QLocale polish(QLocale::Polish, QLocale::Poland);

	const QString fileName = testFolder() + QDir::separator() + "distance_points.csv";
	{
		QFile file(fileName);
		QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
		QTextStream out(&file);
		out << "# comment line\n";
		out << "x;y;z;frame\n";
		out << "1,5;-2,25;3,0;7\n";
		out << "0;0;1\n";
		out << "1;2;3;4;5\n";
		out << "gg;hh;ii\n";
	}

	std::vector<sDistanceQueryRow> rows;
	QStringList warnings;
	QString error;
	QVERIFY2(cDistancePointsExport::ParseInputCsv(fileName, polish, &rows, &warnings, &error),
		qPrintable(error));
	QCOMPARE(int(rows.size()), 4);
	// comment and header are skipped; the data rows are kept in file order
	QVERIFY(rows[0].valid);
	QVERIFY(rows[0].hasFrame);
	QCOMPARE(rows[0].frame, 7);
	QVERIFY(qAbs(rows[0].point.x - 1.5) < 1e-12);
	QVERIFY(qAbs(rows[0].point.y + 2.25) < 1e-12);
	QVERIFY(rows[1].valid);
	QVERIFY(!rows[1].hasFrame);
	QCOMPARE(rows[1].frame, 0);
	// too many columns and non-numeric coordinates are echoed with empty results
	QVERIFY(!rows[2].valid);
	QVERIFY(!rows[3].valid);
	// header detection plus the two malformed rows
	QCOMPARE(int(warnings.size()), 3);

	// the same content written with the C locale decimal point
	const QString cFileName = testFolder() + QDir::separator() + "distance_points_c.csv";
	{
		QFile file(cFileName);
		QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
		QTextStream out(&file);
		out << "1.5;-2.25;3.0\n";
	}
	std::vector<sDistanceQueryRow> cRows;
	QVERIFY(cDistancePointsExport::ParseInputCsv(cFileName, QLocale::c(), &cRows, nullptr, &error));
	QCOMPARE(int(cRows.size()), 1);
	QVERIFY(cRows[0].valid);
	QVERIFY(qAbs(cRows[0].point.z - 3.0) < 1e-12);

	// numbers are written back with the locale decimal separator
	QCOMPARE(cDistancePointsExport::formatNumber(1.5, polish), QString("1,5"));
	QCOMPARE(cDistancePointsExport::formatNumber(1.5, QLocale::c()), QString("1.5"));

	// a file without data rows is a fatal error
	const QString emptyFileName = testFolder() + QDir::separator() + "distance_points_empty.csv";
	{
		QFile file(emptyFileName);
		QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
		file.write("# nothing here\n");
	}
	std::vector<sDistanceQueryRow> emptyRows;
	QVERIFY(
		!cDistancePointsExport::ParseInputCsv(emptyFileName, polish, &emptyRows, nullptr, &error));
	QVERIFY(!error.isEmpty());

	// a missing input file is reported
	QVERIFY(!cDistancePointsExport::ParseInputCsv(
		testFolder() + QDir::separator() + "no_such_points.csv", polish, &emptyRows, nullptr, &error));
	QVERIFY(!error.isEmpty());
}
