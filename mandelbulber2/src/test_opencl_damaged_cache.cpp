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
 * test of the cache for compiled OpenCL programs with damaged files
 */

#include "test.hpp"

#include <QTemporaryDir>

#include "initparameters.hpp"
#include "opencl_engine.h"
#include "opencl_global.h"
#include "opencl_hardware.h"
#include "parameters.hpp"
#include "system_directories.hpp"

#ifdef USE_OPENCL
namespace
{
// compiles a small program in the same way as the render engines
class cDamagedCacheEngine : public cOpenClEngine
{
public:
	explicit cDamagedCacheEngine(cOpenClHardware *hardware) : cOpenClEngine(hardware) {}

	bool LoadSourcesAndCompile(std::shared_ptr<const cParameterContainer>, QString *) override
	{
		definesCollector.clear();
		QString errorText;
		return Build("kernel void damagedCache(global float *out) { out[get_global_id(0)] = 1.0f; }",
						 &errorText, true)
					 && CreateKernels();
	}
	void RegisterInputOutputBuffers(std::shared_ptr<const cParameterContainer>) override {}

protected:
	QString GetKernelName() override { return "damagedCache"; }
	size_t CalcNeededMemory() override { return 0; }
};

// uses an empty cache folder, and sets the changed values back at the end of the test
struct sOpenClTestEnvironment
{
	QTemporaryDir folder;
	const QString dataDirectory = systemDirectories.GetDataDirectoryHidden();
	const bool enabled = gPar->Get<bool>("opencl_enabled");
	const int platform = gPar->Get<int>("opencl_platform");

	sOpenClTestEnvironment()
	{
		systemDirectories.SetDataDirectoryHidden(folder.path() + "/");
		QDir().mkpath(systemDirectories.GetOpenCLCacheFolder());
		gPar->Set("opencl_enabled", true);
		gOpenCl->InitPlatfromAndDevices(false);
	}
	~sOpenClTestEnvironment()
	{
		gPar->Set("opencl_enabled", enabled);
		gPar->Set("opencl_platform", platform);
		systemDirectories.SetDataDirectoryHidden(dataDirectory);
	}
};
} // namespace
#endif

// called by Test::renderSimpleWrapper()
void TestOpenClDamagedCache()
{
#ifdef USE_OPENCL
	const sOpenClTestEnvironment environment;
	if (gOpenCl->openClHardware->getEnabledDevices().isEmpty()) return;

	const auto compile = []()
	{
		cDamagedCacheEngine engine(gOpenCl->openClHardware);
		return engine.LoadSourcesAndCompile(nullptr, nullptr);
	};
	QVERIFY(compile());

	const QDir cache(systemDirectories.GetOpenCLCacheFolder());
	const QStringList files = cache.entryList(QDir::Files);
	QCOMPARE(files.size(), gOpenCl->openClHardware->getEnabledDevices().size());
	QFile file(cache.filePath(files.first()));
	QVERIFY(file.open(QIODevice::ReadOnly));
	const QByteArray good = file.readAll();
	file.close();
	QVERIFY(good.size() > 100);

	// a damaged file is compiled again and replaced
	for (const QByteArray &damaged : {QByteArray(), QByteArray("not a program"), good.left(20),
				 good.left(good.size() / 2), good.left(good.size() - 20)})
	{
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(damaged);
		file.close();
		QVERIFY2(compile(), qPrintable(QString("%1 of %2 bytes").arg(damaged.size()).arg(good.size())));
		QVERIFY(file.open(QIODevice::ReadOnly));
		QCOMPARE(file.readAll().size(), good.size());
		file.close();
	}
	QCOMPARE(cache.entryList(QDir::Files), files);
#endif
}
