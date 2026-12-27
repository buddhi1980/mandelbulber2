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
 * test of OpenCL programs for several devices of the same model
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
// the first device is there twice, like two graphics cards of the same model
class cTwoDevices : public cOpenClHardware
{
public:
	explicit cTwoDevices(bool sameDriver)
	{
		const int platform = gPar->Get<int>("opencl_platform");
		const auto type = cOpenClDevice::enumOpenClDeviceType(gPar->Get<int>("opencl_device_type"));
		ListOpenClPlatforms();
		ListOpenClDevices(platform, type);
		if (clDeviceWorkers.isEmpty()) return;

		cOpenClDevice::sDeviceInformation information = devicesInformation.first();
		if (!sameDriver) information.driverVersion += " other";
		devicesInformation = {devicesInformation.first(), information};
		clDeviceWorkers = {
			clDeviceWorkers.first(), cOpenClDevice(clDeviceWorkers.first().getDevice(), information)};
		EnableDevice(0);
		EnableDevice(1);
		CreateAllContexts(platform, type);
	}
};

// compiles a small program in the same way as the render engines
class cIdenticalDevicesEngine : public cOpenClEngine
{
public:
	explicit cIdenticalDevicesEngine(cOpenClHardware *hardware) : cOpenClEngine(hardware) {}

	bool LoadSourcesAndCompile(std::shared_ptr<const cParameterContainer>, QString *) override
	{
		definesCollector.clear();
		QString errorText;
		return Build("kernel void identical(global float *out) { out[get_global_id(0)] = 1.0f; }",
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
	QString GetKernelName() override { return "identical"; }
	size_t CalcNeededMemory() override { return 0; }
};

// uses an empty cache folder, and sets the changed values back at the end of the test
struct sTwoDevicesEnvironment
{
	QTemporaryDir folder;
	const QString dataDirectory = systemDirectories.GetDataDirectoryHidden();
	const bool enabled = gPar->Get<bool>("opencl_enabled");
	const int platform = gPar->Get<int>("opencl_platform");

	sTwoDevicesEnvironment()
	{
		systemDirectories.SetDataDirectoryHidden(folder.path() + "/");
		QDir().mkpath(systemDirectories.GetOpenCLCacheFolder());
		gPar->Set("opencl_enabled", true);
		gOpenCl->InitPlatfromAndDevices(false);
	}
	~sTwoDevicesEnvironment()
	{
		gPar->Set("opencl_enabled", enabled);
		gPar->Set("opencl_platform", platform);
		systemDirectories.SetDataDirectoryHidden(dataDirectory);
	}
};
} // namespace
#endif

// called by Test::testFlightWrapper()
void TestOpenClIdenticalDevices()
{
#ifdef USE_OPENCL
	const sTwoDevicesEnvironment environment;
	if (gOpenCl->openClHardware->getEnabledDevices().isEmpty()) return;

	const QDir cache(systemDirectories.GetOpenCLCacheFolder());
	// another driver version first: both devices need their own compilation
	for (const bool sameDriver : {false, true})
	{
		for (const QString &file : cache.entryList(QDir::Files))
			QVERIFY(QFile::remove(cache.filePath(file)));

		cTwoDevices hardware(sameDriver);
		QCOMPARE(hardware.getEnabledDevices().size(), 2);
		cIdenticalDevicesEngine first(&hardware);
		QVERIFY(first.LoadSourcesAndCompile(nullptr, nullptr));
		QCOMPARE(first.NumberOfCompilations(), sameDriver ? 1 : 2);
		QCOMPARE(cache.entryList(QDir::Files).size(), 2);

		// the next engine finds both programs in the cache
		cIdenticalDevicesEngine second(&hardware);
		QVERIFY(second.LoadSourcesAndCompile(nullptr, nullptr));
		QCOMPARE(second.NumberOfCompilations(), 0);
	}
#endif
}
