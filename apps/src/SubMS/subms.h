// # Copyright (C) 2021
// # Associated Universities, Inc. Washington DC, USA.
// #
// # This library is free software; you can redistribute it and/or modify it
// # under the terms of the GNU Library General Public License as published by
// # the Free Software Foundation; either version 2 of the License, or (at your
// # option) any later version.
// #
// # This library is distributed in the hope that it will be useful, but WITHOUT
// # ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
// # FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Library General Public
// # License for more details.is
// #
// # You should have received a copy of the GNU Library General Public License
// # along with this library; if not, write to the Free Software Foundation,
// # Inc., 675 Massachusetts Ave, Cambridge, MA 02139, USA.
// #
// # Correspondence concerning this should be addressed as follows:
// #        Postal address: National Radio Astronomy Observatory
// #                        1003 Lopezville Road,
// #                        Socorro, NM - 87801, USA
// #
// # $Id$

#ifndef SUBMS_H
#define SUBMS_H

#include <casacore/casa/aips.h>
#include <casacore/ms/MSSel/MSSelection.h>
#include <casacore/ms/MSSel/MSSelectionError.h>
#include <casacore/ms/MSSel/MSSelectionTools.h>
#include <msvis/MSVis/SubMS.h>

using namespace std;
using namespace casa;
using namespace casacore;
//
//-------------------------------------------------------------------------
//
//
//-------------------------------------------------------------------------
//
/**
 * @fn void SubMS_func(const std::string& MSName, const std::string& subMSName, const std::string& fieldStr, const std::string& spwStr, const std::string& uvDistStr)
 * @brief Creates a subset of a MeasurementSet.
 * @param MSName The name of the original MeasurementSet.
 * @param subMSName The name of the subset MeasurementSet to be created.
 * @param fieldStr The field string to select specific fields.
 * @param spwStr The spectral window string to select specific spectral windows.
 * @param uvDistStr The UV distance string to select specific UV distances.
 */
void SubMS_func(const std::string& MSNBuf="", const std::string& OutMSBuf="",
		const std::string& WhichColStr="data", const bool& deepCopy=false,
		const std::string& fieldStr="*",const std::string& timeStr="",
		const std::string& spwStr="*", const std::string& baselineStr="",
		const std::string& scanStr="", const std::string& arrayStr="",
		const std::string& uvdistStr="",const std::string& taqlStr="",
		const float integ=-1, const int chanStep=1,
		const std::string& combineStr="", const std::string& corrStr="",
		const std::string& intentStr="", const std::string& obsStr="");


/**
 * @brief This function provides a user interface for the command line interface (CLI) of the subms program.
 * 
 * @param restart A boolean flag indicating whether to restart the CLI or not.
 * @param argc The number of command line arguments.
 * @param argv An array of command line arguments.
 * @param interactive  A boolean parameter indicating whether to run in the interactive mode
 * @param MSNBuf A string reference to store the input MS name.
 * @param OutMSBuf A string reference to store the output MS name.
 * @param WhichColStr A string reference to store the data column name.
 * @param deepCopy An integer reference to store the deep copy flag.
 * @param fieldStr A string reference to store the field name.
 * @param timeStr A string reference to store the time range.
 * @param spwStr A string reference to store the spectral window name.
 * @param baselineStr A string reference to store the baseline name.
 * @param scanStr A string reference to store the scan name.
 * @param arrayStr A string reference to store the array name.
 * @param uvdistStr A string reference to store the uv distance range.
 * @param taqlStr A string reference to store the TAQL query.
 * @param integ A float reference to store the integration time.
 * @param chanStep An integer reference to store the channel averaging width.
 * @param combineStr A string reference to store the time-averaging combine columns.
 * @param corrStr A string reference to store the correlation selection.
 * @param intentStr A string reference to store the scan intent selection.
 * @param obsStr A string reference to store the observation ID selection.
 */
void UI(bool restart, int argc, char **argv, bool interactive, std::string& MSNBuf, std::string& OutMSBuf,
	std::string& WhichColStr,int& deepCopy,std::string& fieldStr, std::string& timeStr,
	std::string& spwStr, std::string& baselineStr,std::string& scanStr, std::string& arrayStr,
	std::string& uvdistStr,std::string& taqlStr,float& integ,int& chanStep,std::string& combineStr,
	std::string& corrStr,std::string& intentStr,std::string& obsStr);


#endif
