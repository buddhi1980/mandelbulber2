/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * test of the cache for OpenCL programs when another device is selected
 */

#include <QTemporaryDir>
#include <QtTest/QtTest>

#include "initparameters.hpp"
#include "opencl_engine.h"
#include "opencl_global.h"
#include "opencl_hardware.h"
#include "parameters.hpp"
#include "system_directories.hpp"

#ifdef USE_OPENCL
namespace
{
// two different devices, of which only one is selected. The first real device stands for both, so
// the test needs only one graphics card.
class cOneOfTwoDevices : public cOpenClHardware
{
public:
	explicit cOneOfTwoDevices(int selected)
	{
		const int platform = gPar->Get<int>("opencl_platform");
		const auto type = cOpenClDevice::enumOpenClDeviceType(gPar->Get<int>("opencl_device_type"));
		ListOpenClPlatforms();
		ListOpenClDevices(platform, type);
		if (clDeviceWorkers.isEmpty()) return;

		cOpenClDevice::sDeviceInformation other = devicesInformation.first();
		other.deviceName += " other";
		other.hash = "abc";
		devicesInformation = {devicesInformation.first(), other};
		clDeviceWorkers = {
			clDeviceWorkers.first(), cOpenClDevice(clDeviceWorkers.first().getDevice(), other)};
		EnableDevice(selected);
		CreateAllContexts(platform, type);
	}
};

// compiles a small program in the same way as the render engines
class cSelectedDeviceEngine : public cOpenClEngine
{
public:
	explicit cSelectedDeviceEngine(cOpenClHardware *hardware) : cOpenClEngine(hardware) {}

	bool LoadSourcesAndCompile(std::shared_ptr<const cParameterContainer>, QString *) override
	{
		definesCollector.clear();
		QString errorText;
		return Build("kernel void selected(global float *out) { out[get_global_id(0)] = 1.0f; }",
						 &errorText, true)
					 && CreateKernels();
	}
	void RegisterInputOutputBuffers(std::shared_ptr<const cParameterContainer>) override {}

	// only a program that was compiled from its source has the options of the compiler
	int NumberOfCompilations() const
	{
		int count = 0;
		for (int d = 0; d < clPrograms.size(); d++)
		{
			const std::string options =
				clPrograms[d]->getBuildInfo<CL_PROGRAM_BUILD_OPTIONS>(*hardware->getEnabledDevices().at(d));
			if (options.find("-DOPENCL_KERNEL_CODE") != std::string::npos) count++;
		}
		return count;
	}

protected:
	QString GetKernelName() override { return "selected"; }
	size_t CalcNeededMemory() override { return 0; }
};

// uses an empty cache folder, and sets the changed values back at the end of the test
struct sSelectedDeviceEnvironment
{
	QTemporaryDir folder;
	const QString dataDirectory = systemDirectories.GetDataDirectoryHidden();
	const bool enabled = gPar->Get<bool>("opencl_enabled");
	const int platform = gPar->Get<int>("opencl_platform");

	sSelectedDeviceEnvironment()
	{
		systemDirectories.SetDataDirectoryHidden(folder.path() + "/");
		QDir().mkpath(systemDirectories.GetOpenCLCacheFolder());
		gPar->Set("opencl_enabled", true);
		gOpenCl->InitPlatfromAndDevices(false);
	}
	~sSelectedDeviceEnvironment()
	{
		gPar->Set("opencl_enabled", enabled);
		gPar->Set("opencl_platform", platform);
		systemDirectories.SetDataDirectoryHidden(dataDirectory);
	}
};
} // namespace
#endif

// called by Test::testKeyframeWrapper()
void TestOpenClSelectedDevice()
{
#ifdef USE_OPENCL
	const sSelectedDeviceEnvironment environment;
	if (gOpenCl->openClHardware->getEnabledDevices().isEmpty()) return;

	const QDir cache(systemDirectories.GetOpenCLCacheFolder());
	// the program of the first device must not be used for the second one
	for (const int selected : {0, 1})
	{
		cOneOfTwoDevices hardware(selected);
		QCOMPARE(hardware.getEnabledDevices().size(), 1);
		cSelectedDeviceEngine first(&hardware);
		QVERIFY(first.LoadSourcesAndCompile(nullptr, nullptr));
		QCOMPARE(first.NumberOfCompilations(), 1);
		QCOMPARE(cache.entryList(QDir::Files).size(), selected + 1);

		// each device finds its own program in the cache
		cSelectedDeviceEngine second(&hardware);
		QVERIFY(second.LoadSourcesAndCompile(nullptr, nullptr));
		QCOMPARE(second.NumberOfCompilations(), 0);
	}
#endif
}
