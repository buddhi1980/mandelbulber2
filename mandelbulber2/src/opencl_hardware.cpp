/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2017-22 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com), Robert Pancoast (RobertPancoast77@gmail.com)
 *
 * These objects enable an OpenCL backend definition.
 */

#include "opencl_hardware.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QSettings>

#include "error_message.hpp"
#include "opencl_device.h"
#include "system_directories.hpp"
#include "write_log.hpp"

#ifdef USE_OPENCL
bool cOpenClHardware::tdrMessageShown = false;
#endif

cOpenClHardware::cOpenClHardware(QObject *parent) : QObject(parent)
{
	openClAvailable = false;
	contextReady = false;
	// initialize multi-gpu devices' indices list with empty QList
	selectedDevicesIndices = QList<int>();
	missingOpenClDLL = false;
	selectedPlatformIndex = 0;

#ifdef USE_OPENCL
#ifdef _WIN32
#ifndef _MSC_VER
	const std::wstring openclDll(L"OpenCL.dll");
	int err = clewInit(openclDll.c_str());
	if (err)
	{
		qCritical() << clewErrorString(err);
		missingOpenClDLL = true;
	}
#endif //   _MSC_VER
#endif
	isNVidia = false;
	isAMD = false;

	// first context is created to query number of available devices
	contexts.resize(1);
	contexts[0] = nullptr;
#endif
}

cOpenClHardware::~cOpenClHardware()
{
#ifdef USE_OPENCL
	// deleting existing contexts
	contexts.clear();
#endif
}

#ifdef USE_OPENCL
void cOpenClHardware::ListOpenClPlatforms()
{
	clPlatforms.clear();
	platformsInformation.clear();

	if (!missingOpenClDLL)
	{
		// getting list of available platforms
		cl::Platform::get(&clPlatforms);
		if (checkErr(clPlatforms.size() != 0 ? CL_SUCCESS : -1, "cl::Platform::get"))
		{
			openClAvailable = true;

			std::string platformName;
			std::string platformVendor;
			std::string platformVersion;
			std::string platformProfile;

			// collecting information about platforms
			for (unsigned int i = 0; i < clPlatforms.size(); i++)
			{
				clPlatforms[i].getInfo(cl_platform_info(CL_PLATFORM_NAME), &platformName);
				clPlatforms[i].getInfo(cl_platform_info(CL_PLATFORM_VENDOR), &platformVendor);
				clPlatforms[i].getInfo(cl_platform_info(CL_PLATFORM_VERSION), &platformVersion);
				clPlatforms[i].getInfo(cl_platform_info(CL_PLATFORM_PROFILE), &platformProfile);

				sPlatformInformation platformInformation;
				platformInformation.name = platformName.c_str();
				platformInformation.vendor = platformVendor.c_str();
				platformInformation.version = platformVersion.c_str();
				platformInformation.profile = platformProfile.c_str();

				WriteLog(QString("OpenCL platform #") + QString::number(i) + ": " + platformInformation.name
									 + " " + platformInformation.vendor + " " + platformInformation.version + " "
									 + platformInformation.profile,
					2);

				platformsInformation.append(platformInformation);
			}
		}
		else
		{
			openClAvailable = false;
			cErrorMessage::showMessage(QObject::tr("There are no valid OpenCl platforms in the system"),
				cErrorMessage::errorMessage);
		}
	}
	else
	{
		openClAvailable = false;
		cErrorMessage::showMessage(
			QObject::tr("Missing OpenCL.dll in the system"), cErrorMessage::errorMessage);
	}
}

std::shared_ptr<cl::Context> cOpenClHardware::CreateOneContext(
	int platformIndex, cOpenClDevice::enumOpenClDeviceType deviceType, cl_int *err)
{
	// context operates exclusively with (1) platform
	cl_context_properties cProps[3] = {
		CL_CONTEXT_PLATFORM, cl_context_properties((clPlatforms[platformIndex])()), 0};

	std::shared_ptr<cl::Context> context;

	switch (deviceType)
	{
		case cOpenClDevice::openClDeviceTypeACC:
			context.reset(new cl::Context(CL_DEVICE_TYPE_ACCELERATOR, cProps, nullptr, nullptr, err));
			break;
		case cOpenClDevice::openClDeviceTypeALL:
			context.reset(new cl::Context(CL_DEVICE_TYPE_ALL, cProps, nullptr, nullptr, err));
			break;
		case cOpenClDevice::openClDeviceTypeCPU:
			context.reset(new cl::Context(CL_DEVICE_TYPE_CPU, cProps, nullptr, nullptr, err));
			break;
		case cOpenClDevice::openClDeviceTypeDEF:
			context.reset(new cl::Context(CL_DEVICE_TYPE_DEFAULT, cProps, nullptr, nullptr, err));
			break;
		case cOpenClDevice::openClDeviceTypeGPU:
			context.reset(new cl::Context(CL_DEVICE_TYPE_GPU, cProps, nullptr, nullptr, err));
			break;
	}
	return context;
}

std::shared_ptr<cl::Context> cOpenClHardware::CreateOneContextForDevice(
	int platformIndex, cl::Device *device, cl_int *err)
{
	// context operates exclusively with (1) platform
	cl_context_properties cProps[3] = {
		CL_CONTEXT_PLATFORM, cl_context_properties((clPlatforms[platformIndex])()), 0};

	std::shared_ptr<cl::Context> context(new cl::Context(*device, cProps, nullptr, nullptr, err));
	return context;
}

void cOpenClHardware::CreateAllContexts(
	int platformIndex, cOpenClDevice::enumOpenClDeviceType deviceType)
{
	// deviceType is reserved for future per-device-type context creation
	Q_UNUSED(deviceType);
	selectedPlatformIndex = platformIndex;
	if (platformIndex >= 0)
	{
		if (openClAvailable)
		{
			QList<cl::Device *> selectedDevices = getEnabledDevices();

			// deleting existing contexts
			contexts.clear();
			contexts.resize(selectedDevices.size());
			contextReady = false;

			cl_int err = 0;

			// Constructs a context including all or a subset of devices of a specified type.
			// supports multiple devices

			int numberOfContexts = selectedDevices.size();

			for (int contextIndex = 0; contextIndex < numberOfContexts; contextIndex++)
			{

				contexts[contextIndex] =
					CreateOneContextForDevice(platformIndex, selectedDevices[contextIndex], &err);
				if (checkErr(err, "Context::Context()"))
				{
					contextReady = true;

					isNVidia =
						platformsInformation[platformIndex].name.contains("nvidia", Qt::CaseInsensitive);
					isAMD = platformsInformation[platformIndex].name.contains("amd", Qt::CaseInsensitive);

					if (contextIndex == 0)
					{
#ifdef _WIN32
						QSettings registry(
							"HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Control\\GraphicsDrivers",
							QSettings::Registry32Format);
						int tdrDelay = registry.value("TdrDelay").toInt();
						int tdrLevel = registry.value("TdrLevel").toInt();
						bool tdrLevelIsSet = registry.contains("TdrLevel");

						if (!tdrLevelIsSet || (tdrLevelIsSet && tdrLevel > 0))
						{
							if (tdrDelay < 5)
							{
								if (!tdrMessageShown)
								{
									cErrorMessage::showMessage(
										tr("Timeout detection in graphics driver is not disabled\n"
											 "Run TDR__disable script from %1\n"
											 "as administrator\n"
											 "Timeout detection can cause graphics driver restarts\n"
											 "during rendering of difficult fractals or effects.")
											.arg(systemDirectories.sharedDir),
										cErrorMessage::warningMessage);
									tdrMessageShown = true;
								}
							}
						}
#endif
					}
				}
				else
				{
					contextReady = false;
					cErrorMessage::showMessage(
						QObject::tr("OpenCL %1 cannot be created!").arg(QObject::tr("context")),
						cErrorMessage::errorMessage);
				}
			}
		}
		else
		{
			qCritical() << "OpenCl is not available";
			contextReady = false;
		}
	}
	else
	{
		qCritical() << "OpenCL platform index is negative number!";
		contextReady = false;
	}
}

void cOpenClHardware::ListOpenClDevices(
	int platformIndex, cOpenClDevice::enumOpenClDeviceType deviceType)
{
	cl_int err = 0;

	selectedPlatformIndex = platformIndex;
	contextReady = false;

	std::shared_ptr<cl::Context> context;

	devicesInformation.clear();
	clDeviceWorkers.clear();

	if (clPlatforms.empty()) return;

	if (platformIndex >= 0)
	{
		context = CreateOneContext(platformIndex, deviceType, &err);
		if (checkErr(err, "Context::Context()"))
		{
			contextReady = true;
		}
	}

	if (contextReady)
	{
		clDevices = context->getInfo<CL_CONTEXT_DEVICES>(&err);

		if (checkErr(err, "Context::getInfo()"))
		{
			if (clDevices.size() > 0)
			{
				for (unsigned int i = 0; i < clDevices.size(); i++)
				{
					cOpenClDevice::sDeviceInformation deviceInformation;
					clDevices[i].getInfo(CL_DEVICE_MAX_COMPUTE_UNITS, &deviceInformation.deviceAvailable);
					clDevices[i].getInfo(CL_DEVICE_COMPILER_AVAILABLE, &deviceInformation.compilerAvailable);
					clDevices[i].getInfo(CL_DEVICE_DOUBLE_FP_CONFIG, &deviceInformation.doubleFpConfig);
					clDevices[i].getInfo(
						CL_DEVICE_GLOBAL_MEM_CACHE_SIZE, &deviceInformation.globalMemCacheSize);
					clDevices[i].getInfo(
						CL_DEVICE_GLOBAL_MEM_CACHELINE_SIZE, &deviceInformation.globalMemCachelineSize);
					clDevices[i].getInfo(CL_DEVICE_GLOBAL_MEM_SIZE, &deviceInformation.globalMemSize);
					clDevices[i].getInfo(CL_DEVICE_LOCAL_MEM_SIZE, &deviceInformation.localMemSize);
					clDevices[i].getInfo(CL_DEVICE_MAX_CLOCK_FREQUENCY, &deviceInformation.maxClockFrequency);
					clDevices[i].getInfo(CL_DEVICE_MAX_COMPUTE_UNITS, &deviceInformation.maxComputeUnits);
					clDevices[i].getInfo(
						CL_DEVICE_MAX_CONSTANT_BUFFER_SIZE, &deviceInformation.maxConstantBufferSize);
					clDevices[i].getInfo(CL_DEVICE_MAX_MEM_ALLOC_SIZE, &deviceInformation.maxMemAllocSize);
					clDevices[i].getInfo(CL_DEVICE_MAX_PARAMETER_SIZE, &deviceInformation.maxParameterSize);
					clDevices[i].getInfo(CL_DEVICE_MAX_WORK_GROUP_SIZE, &deviceInformation.maxWorkGroupSize);

					std::string deviceName;
					clDevices[i].getInfo(CL_DEVICE_NAME, &deviceName);
					deviceInformation.deviceName = QString(deviceName.c_str());

					std::string deviceVersion;
					clDevices[i].getInfo(CL_DEVICE_VERSION, &deviceVersion);
					deviceInformation.deviceVersion = QString(deviceVersion.c_str());

					std::string driverVersion;
					clDevices[i].getInfo(CL_DRIVER_VERSION, &driverVersion);
					deviceInformation.driverVersion = QString(driverVersion.c_str());

					std::string extensions;
					clDevices[i].getInfo(CL_DEVICE_EXTENSIONS, &extensions);
					deviceInformation.extensions = QString(extensions.c_str());

					WriteLogInt("OpenCL Device # ", i, 2);
					WriteLogInt("CL_DEVICE_MAX_COMPUTE_UNITS", deviceInformation.deviceAvailable, 2);
					WriteLogInt("CL_DEVICE_COMPILER_AVAILABLE", deviceInformation.compilerAvailable, 2);
					WriteLogInt("CL_DEVICE_DOUBLE_FP_CONFIG", deviceInformation.doubleFpConfig, 2);
					WriteLogInt("CL_DEVICE_GLOBAL_MEM_CACHE_SIZE", deviceInformation.globalMemCacheSize, 2);
					WriteLogInt(
						"CL_DEVICE_GLOBAL_MEM_CACHELINE_SIZE", deviceInformation.globalMemCachelineSize, 2);
					WriteLogInt("CL_DEVICE_GLOBAL_MEM_SIZE", deviceInformation.globalMemSize, 2);
					WriteLogInt("CL_DEVICE_LOCAL_MEM_SIZE", deviceInformation.localMemSize, 2);
					WriteLogInt("CL_DEVICE_MAX_CLOCK_FREQUENCY", deviceInformation.maxClockFrequency, 2);
					WriteLogInt("CL_DEVICE_MAX_COMPUTE_UNITS", deviceInformation.maxComputeUnits, 2);
					WriteLogInt(
						"CL_DEVICE_MAX_CONSTANT_BUFFER_SIZE", deviceInformation.maxConstantBufferSize, 2);
					WriteLogInt("CL_DEVICE_MAX_MEM_ALLOC_SIZE", deviceInformation.maxMemAllocSize, 2);
					WriteLogSizeT("CL_DEVICE_MAX_PARAMETER_SIZE", deviceInformation.maxParameterSize, 2);
					WriteLogSizeT("CL_DEVICE_MAX_WORK_GROUP_SIZE", deviceInformation.maxWorkGroupSize, 2);
					WriteLogString("CL_DEVICE_NAME", deviceInformation.deviceName, 2);
					WriteLogString("CL_DEVICE_VERSION", deviceInformation.deviceVersion, 2);
					WriteLogString("CL_DRIVER_VERSION", deviceInformation.driverVersion, 2);
					WriteLogString("CL_DEVICE_EXTENSIONS", deviceInformation.extensions, 2);

					// calculate hash code
					QCryptographicHash hashCrypt(QCryptographicHash::Md4);
					hashCrypt.addData(deviceInformation.deviceName.toLocal8Bit());
					hashCrypt.addData(deviceInformation.deviceVersion.toLocal8Bit());
					QString indexString = QString::number(i);
					hashCrypt.addData(indexString.toLocal8Bit());
					deviceInformation.hash = hashCrypt.result().left(3);

					devicesInformation.append(deviceInformation);

					clDeviceWorkers.append(cOpenClDevice(&clDevices[i], deviceInformation));
				}
			}
			else
			{
				cErrorMessage::showMessage(
					QObject::tr("There are no available devices for selected OpenCL platform"),
					cErrorMessage::errorMessage);
			}
		}
		else
		{
			cErrorMessage::showMessage(QObject::tr("Cannot list devices from selected OpenCL platform"),
				cErrorMessage::errorMessage);
		}
	}
}

bool cOpenClHardware::checkErr(cl_int err, QString functionName)
{
	if (err != CL_SUCCESS)
	{
		qCritical() << "OpenCl ERROR: " << functionName << " (" << err << ")";
		return false;
	}
	else
		return true;
}

void cOpenClHardware::EnableDevice(int index)
{
	if (index < devicesInformation.size())
	{
		if (devicesInformation[index].compilerAvailable)
		{
			selectedDevicesIndices.removeAll(index);
			selectedDevicesIndices.append(index);
			clDeviceWorkers[index].Enable();
		}
		else
		{
			qCritical() << "Selected device doesn't have compiler";
		}
	}
	else
	{
		qCritical() << "Too high device index";
	}
}

void cOpenClHardware::DisableDevice(int index)
{
	clDeviceWorkers[index].Disable();
}

void cOpenClHardware::EnableDevicesByHashList(const QString &list, bool reportFallback)
{
	QStringList stringList = list.split("|");

	// disable all devices
	selectedDevicesIndices.clear();
	for (int dev = 0; dev < clDeviceWorkers.size(); dev++)
	{
		DisableDevice(dev);
	}

	if (clDeviceWorkers.size() > 0)
	{
		// enable only devices from list
		for (int i = 0; i < stringList.size(); i++)
		{
			QByteArray hashFromList = QByteArray::fromHex(stringList.at(i).toLocal8Bit());

			for (int dev = 0; dev < clDeviceWorkers.size(); dev++)
			{
				QByteArray hashFromDevice = clDeviceWorkers[dev].getDeviceInformation().hash;
				if (hashFromDevice.left(3) == hashFromList.left(3))
				{
					EnableDevice(dev);
					WriteLog(QString("Device ") + clDeviceWorkers[dev].getDeviceInformation().deviceName
										 + " enabled",
						3);
				}
			}
		}

		if (selectedDevicesIndices.isEmpty())
		{
			// nothing is selected yet, or the selected devices are not available: use the first one
			if (reportFallback)
			{
				QString message = list.isEmpty()
														? QObject::tr("No OpenCL device is selected.")
														: QObject::tr("The selected OpenCL devices are not available.");
				message += "\n"
									 + QObject::tr("Using the first available device: %1")
											 .arg(clDeviceWorkers[0].getDeviceInformation().deviceName);
				// without a GUI the program runs as a QCoreApplication, not a QApplication
				if (!qobject_cast<QApplication *>(QCoreApplication::instance()))
					message += "\n"
										 + QObject::tr(
											 "Use -g or -G to select GPU devices from the command line, or "
											 "see --help-opencl to choose devices with opencl_device_list.");
				else
					message += "\n" + QObject::tr("Select the OpenCL devices in the program preferences.");
				cErrorMessage::showMessage(message, cErrorMessage::warningMessage, nullptr);
			}

			EnableDevice(0);
		}
	}
}

#endif
