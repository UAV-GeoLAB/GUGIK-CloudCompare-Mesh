# GUGIK mesh analysis plugin for CloudCompare.
#
# This folder is built from inside CloudCompare's source tree: scripts/bootstrap.ps1 links it
# (as a directory junction) to 3rdparty/CloudCompare-<version>/plugins/private/qGugikMesh,
# which CloudCompare's plugins/CMakeLists.txt adds automatically. There is one source tree
# per supported CloudCompare version (2.13.2, 2.14.0), see scripts/CcTargets.ps1.
#
# Notes from CloudCompare's plugins/cmake/Plugins.cmake (AddPlugin):
#   - the .qrc file must be named after this folder: qGugikMesh.qrc
#   - info.json must sit next to this file (here it is generated from info.json.in, see below)
#   - AddPlugin links with the *plain* target_link_libraries signature, so this file must
#     use it too (no PRIVATE/PUBLIC keywords) or CMake errors out.

option( PLUGIN_GUGIK_MESH "Build the GUGIK mesh analysis plugin" OFF )

if( PLUGIN_GUGIK_MESH )
	# Plugin version: the only place it is set
	project( QGUGIK_MESH_PLUGIN VERSION 1.1.0 )

	# --- CloudCompare version ----------------------------------------------------------------
	# Read from qCC's project( CloudCompare VERSION x.y.z ): qCC is configured after the plugins,
	# so CloudCompare_VERSION is not set yet. The code gets it as GUGIK_CC_VERSION (see below).
	file( STRINGS "${CMAKE_SOURCE_DIR}/qCC/CMakeLists.txt" _ccProject
		REGEX "^[ \t]*project[ \t]*\\([ \t]*CloudCompare[ \t]+VERSION" LIMIT_COUNT 1 )
	if( NOT _ccProject MATCHES "VERSION[ \t]+([0-9]+)\\.([0-9]+)\\.([0-9]+)" )
		message( FATAL_ERROR "${PROJECT_NAME}: no project( CloudCompare VERSION ... ) in ${CMAKE_SOURCE_DIR}/qCC/CMakeLists.txt." )
	endif()
	set( GUGIK_CC_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}" )
	math( EXPR GUGIK_CC_VERSION_NUMBER "${CMAKE_MATCH_1} * 10000 + ${CMAKE_MATCH_2} * 100 + ${CMAKE_MATCH_3}" )
	message( STATUS "${PROJECT_NAME}: building for CloudCompare ${GUGIK_CC_VERSION}" )

	# --- Guards: the DLL is loaded by the official CloudCompare Windows build ----------------
	# (x64, release, the Qt and MSVC toolset below). A mismatch gives a plugin that silently
	# fails to load or crashes, so fail at configure time instead.
	#   _qtSeries: Qt only loads plugins built with the same major and an older-or-equal minor
	#              version; we require the same major.minor as the official build
	#   _msvcMax:  CloudCompare ships the C++ runtime of its toolset next to CloudCompare.exe, and
	#              that copy is the one the plugin gets at runtime. Code built by a newer toolset
	#              may need a newer runtime.
	if( GUGIK_CC_VERSION VERSION_GREATER_EQUAL 2.13 AND GUGIK_CC_VERSION VERSION_LESS 2.14 )
		set( _qtMajor 5 )
		set( _qtSeries 5.15 )
		set( _qtNext 5.16 )
		set( _qtOfficial 5.15.2 )
		set( _qtDir "C:/Qt/5.15.2/msvc2019_64" )
		set( _msvcMax 1916 )   # MSVC_VERSION 1910-1916 = v141 (VS 2017)
		set( _toolset "v141 (vcvarsall -vcvars_ver=14.16)" )
	elseif( GUGIK_CC_VERSION VERSION_GREATER_EQUAL 2.14 AND GUGIK_CC_VERSION VERSION_LESS 2.15 )
		set( _qtMajor 6 )
		set( _qtSeries 6.8 )
		set( _qtNext 6.9 )
		set( _qtOfficial 6.8.3 )
		set( _qtDir "C:/Qt/6.8.3/msvc2022_64" )
		set( _msvcMax 1944 )   # MSVC_VERSION 1944 = v143 14.44 (VS 2022 17.14)
		set( _toolset "v143 14.44 (vcvarsall -vcvars_ver=14.44)" )
	else()
		message( FATAL_ERROR "${PROJECT_NAME}: CloudCompare ${GUGIK_CC_VERSION} is not supported (2.13.x, 2.14.x). Add it here and to scripts/CcTargets.ps1." )
	endif()

	if( NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 )
		message( FATAL_ERROR "${PROJECT_NAME}: build with MSVC for x64 (CloudCompare ${GUGIK_CC_VERSION} for Windows is built with MSVC ${_toolset} x64)." )
	endif()

	if( MSVC_VERSION GREATER _msvcMax )
		message( WARNING "${PROJECT_NAME}: compiler is newer than the one of CloudCompare ${GUGIK_CC_VERSION} (MSVC_VERSION=${MSVC_VERSION} > ${_msvcMax}), which ships the C++ runtime of that one; build with the ${_toolset} toolset or the plugin may fail to load or crash." )
	endif()

	set( _qtVersion "${Qt${_qtMajor}_VERSION}" )
	if( NOT _qtVersion OR _qtVersion VERSION_LESS _qtSeries OR _qtVersion VERSION_GREATER_EQUAL _qtNext )
		message( FATAL_ERROR "${PROJECT_NAME}: found Qt '${_qtVersion}', but CloudCompare ${GUGIK_CC_VERSION} uses Qt ${_qtOfficial}. Point CMAKE_PREFIX_PATH at ${_qtDir}." )
	elseif( NOT _qtVersion VERSION_EQUAL _qtOfficial )
		message( STATUS "${PROJECT_NAME}: Qt ${_qtVersion} (CloudCompare uses ${_qtOfficial}; avoid Qt API added after ${_qtOfficial})" )
	endif()

	if( CCCORELIB_SCALAR_DOUBLE )
		message( FATAL_ERROR "${PROJECT_NAME}: CCCORELIB_SCALAR_DOUBLE must be OFF to match the official CloudCompare build (ScalarType = float)." )
	endif()

	# --- Plugin metadata ---------------------------------------------------------------------
	# info.json (read by Q_PLUGIN_METADATA and embedded via qGugikMesh.qrc) carries the version
	# from project() above. It is generated next to this file, not in the build folder, because
	# AddPlugin, the .qrc and Q_PLUGIN_METADATA all expect it here; it is git-ignored.
	# configure_file only rewrites it when the content changes, so it does not force rebuilds.
	configure_file( ${CMAKE_CURRENT_SOURCE_DIR}/info.json.in ${CMAKE_CURRENT_SOURCE_DIR}/info.json @ONLY )

	# --- Target -----------------------------------------------------------------------------
	AddPlugin( NAME ${PROJECT_NAME} )

	target_sources( ${PROJECT_NAME}
		PRIVATE
			${CMAKE_CURRENT_SOURCE_DIR}/include/qGugikMesh.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/qGugikMesh.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/GugikCsv.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/GugikCsv.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/TileComments.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/TileComments.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/PluginSettings.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/PluginSettings.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/ScoreColorScale.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/ScoreColorScale.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/ZipExtractor.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/ZipExtractor.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/WorkspaceSettings.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/WorkspaceSettings.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/tools/MeshTileConverter.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/tools/MeshTileConverter.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/tools/BuildFastPreviews.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/tools/BuildFastPreviews.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/tools/BuildFastPreviewsProgressDialog.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/tools/BuildFastPreviewsProgressDialog.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/tools/OpenWorkspace.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/tools/OpenWorkspace.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/tools/SettingsDialog.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/tools/SettingsDialog.cpp
			# Workspace (headers with Q_OBJECT must be listed here for AUTOMOC)
			${CMAKE_CURRENT_SOURCE_DIR}/include/workspace/TileIndexLayer.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/workspace/TileIndexLayer.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/workspace/TileTableModel.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/workspace/TileTableModel.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/workspace/ViewHint.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/workspace/ViewHint.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/workspace/ViewLayout.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/workspace/ViewLayout.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/include/workspace/Workspace.h
			${CMAKE_CURRENT_SOURCE_DIR}/src/workspace/Workspace.cpp
			# Qt Designer forms: AddPlugin enables AUTOUIC (search path: ui/)
			${CMAKE_CURRENT_SOURCE_DIR}/ui/build_fast_previews_options.ui
			${CMAKE_CURRENT_SOURCE_DIR}/ui/build_fast_previews_progress.ui
			${CMAKE_CURRENT_SOURCE_DIR}/ui/gugik_tiles_dock.ui
			${CMAKE_CURRENT_SOURCE_DIR}/ui/settings.ui
	)

	target_include_directories( ${PROJECT_NAME}
		PRIVATE
			${CMAKE_CURRENT_SOURCE_DIR}/include
	)

	# Windows version resource: shows the version from project() in the DLL's
	# Properties > Details. Generated into the build folder; MSVC compiles .rc with rc.exe.
	configure_file( ${CMAKE_CURRENT_SOURCE_DIR}/qGugikMesh.rc.in ${CMAKE_CURRENT_BINARY_DIR}/qGugikMesh.rc @ONLY )
	target_sources( ${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/qGugikMesh.rc )

	# The release Qt inside CloudCompare rejects plugins whose metadata says "debug"
	# ("Cannot mix debug and release libraries"). AddPlugin defines QT_NO_DEBUG only for
	# Release; we also build RelWithDebInfo.
	target_compile_definitions( ${PROJECT_NAME}
		PRIVATE
			$<$<NOT:$<CONFIG:Debug>>:QT_NO_DEBUG>
	)

	# CloudCompare version the code is compiled for, as major * 10000 + minor * 100 + patch
	# (2.14.0 -> 21400), for the few places where CloudCompare's API differs between versions:
	#   #if GUGIK_CC_VERSION >= 21400
	target_compile_definitions( ${PROJECT_NAME}
		PRIVATE
			GUGIK_CC_VERSION=${GUGIK_CC_VERSION_NUMBER}
	)

	# Header-only linear algebra for the mesh analysis code (PCA, plane fitting, ...)
	find_package( Eigen3 3.4 CONFIG REQUIRED )
	target_link_libraries( ${PROJECT_NAME} Eigen3::Eigen )

	# ZIP reading (zlib's minizip). Static library from the overlay triplet of the CloudCompare
	# version (triplets/x64-windows-static-md-v141.cmake or -v143.cmake), so no extra DLL ships
	# with the plugin.
	find_package( minizip CONFIG REQUIRED )
	target_link_libraries( ${PROJECT_NAME} $<IF:$<TARGET_EXISTS:MINIZIP::minizip>,MINIZIP::minizip,MINIZIP::minizipstatic> )
endif()
