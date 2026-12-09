#-*- cmake -*-
# Copyright (C) 2025, 2026
# Associated Universities, Inc. Washington DC, USA.
#
# This library is free software; you can redistribute it and/or modify it
# under the terms of the GNU Library General Public License as published by
# the Free Software Foundation; either version 2 of the License, or (at your
# option) any later version.
#
# This library is distributed in the hope that it will be useful, but WITHOUT
# ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
# FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Library General Public
# License for more details.is
#
# You should have received a copy of the GNU Library General Public License
# along with this library; if not, write to the Free Software Foundation,
# Inc., 675 Massachusetts Ave, Cambridge, MA 02139, USA.
#
# Correspondence concerning this should be addressed as follows:
#        Postal address: National Radio Astronomy Observatory
#                        1003 Lopezville Road,
#                        Socorro, NM - 87801, USA
#
# Casacore external project
include(ExternalProject)

# Create the path ${CMAKE_SOURCE_DIR}/install/data and download the data into it
file(MAKE_DIRECTORY ${CMAKE_SOURCE_DIR}/install/data)
if(CASACORE_DATA_DOWNLOAD)
  ExternalProject_Add(
    DataDownload
    DOWNLOAD_COMMAND bash -c "curl -f ${LIBRA_MEASURES_FTP} | tar -C ${CMAKE_SOURCE_DIR}/install/data -xzf - || curl -f ${LIBRA_MEASURES_HTTPS} | tar -C ${CMAKE_SOURCE_DIR}/install/data -xzf - || (NRAO_FILE=\$(curl -sf ${LIBRA_MEASURES_NRAO_MIRROR}/ | grep -oE 'NRAO_Measures_[0-9]+-[0-9]+\\.ztar' | sort | tail -1) && [ -n \"\$NRAO_FILE\" ] && curl -f ${LIBRA_MEASURES_NRAO_MIRROR}/\$NRAO_FILE | tar -C ${CMAKE_SOURCE_DIR}/install/data -xf -)"
    CONFIGURE_COMMAND ""
    BUILD_COMMAND ""
    INSTALL_COMMAND ""
  )
else()
  ExternalProject_Add(
    DataDownload
    DOWNLOAD_COMMAND ""
    CONFIGURE_COMMAND ""
    BUILD_COMMAND ""
    INSTALL_COMMAND ""
  )
endif()

ExternalProject_Add(
  Casacore
  GIT_REPOSITORY ${LIBRA_CASACORE_GIT_REPOSITORY}
  GIT_TAG        ${LIBRA_CASACORE_GIT_TAG}
  UPDATE_DISCONNECTED TRUE
  SOURCE_DIR     ${LIBRA_DEPENDENCIES_DIR}/casacore
  BINARY_DIR     ${BUILD_DIR}/casacore
  CONFIGURE_COMMAND ${CMAKE_COMMAND} <SOURCE_DIR>
                    -DCMAKE_INSTALL_PREFIX:PATH=${INSTALL_DIR}
                    -DCMAKE_PREFIX_PATH=${INSTALL_DIR}
                    -DCMAKE_INSTALL_LIBDIR=lib
                    -DCMAKE_INSTALL_BINDIR=bin/casacore
                    -DDATA_DIR=${CMAKE_SOURCE_DIR}/install/data
                    -DUSE_OPENMP=ON
                    -DUSE_THREADS=ON
                    -DCMAKE_CXX_FLAGS="-fno-tree-vrp"
                    -DBUILD_FFTPACK_DEPRECATED=ON
                    -DBUILD_TESTING=OFF
                    -DBUILD_PYTHON=OFF
                    -DBUILD_PYTHON3=OFF
                    -DBUILD_DYSCO=ON
                    -DBUILD_SISCO=OFF
                    -DUseCcache=0 
                    -DCMAKE_BUILD_TYPE=${CASA_BUILD_TYPE}
                    -DFFTW_LIBRARIES=${INSTALL_DIR}/lib/ 
                    -DFFTW_ROOT=${INSTALL_DIR}
                    -DFFTW3_INCLUDE_DIR=${INSTALL_DIR}/include
                    ${CCACHE_LAUNCHER}
                    ${SPACK_FLAGS}
  BUILD_COMMAND  make -j${NCORES}
  INSTALL_COMMAND make install
  DEPENDS FFTW_float DataDownload
)
