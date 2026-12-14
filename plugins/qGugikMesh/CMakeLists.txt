# GUGIK mesh analysis plugin for CloudCompare.
#
# This folder is built from inside CloudCompare's source tree: scripts/bootstrap.ps1 links it
# (as a directory junction) to 3rdparty/CloudCompare/plugins/private/qGugikMesh, which
# CloudCompare's plugins/CMakeLists.txt adds automatically.
#
# Notes from CloudCompare's plugins/cmake/Plugins.cmake (AddPlugin):
#   - the .qrc file must be named after this folder: qGugikMesh.qrc
#   - info.json must sit next to this file (here it is generated from info.json.in, see below)
#   - AddPlugin links with the *plain* target_link_libraries signature, so this file must
#     use it too (no PRIVATE/PUBLIC keywords) or CMake errors out.

option( PLUGIN_GUGIK_MESH "Build the GUGIK mesh analysis plugin" OFF )

if( PLUGIN_GUGIK_MESH )
	# Plugin version: the only place it is set
	project( QGUGIK_MESH_PLUGIN VERSION 1.0.1 )

	# --- Guards: the DLL is loaded by the official CloudCompare 2.13.2 Windows build -------
	# (MSVC 2017 v141, x64, release, Qt 5.15.2). A mismatch gives a plugin that silently
	# fails to load or crashes, so fail at configure time instead.
	if( NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 )
		message( FATAL_ERROR "${PROJECT_NAME}: build with MSVC for x64 (CloudCompare 2.13.2 for Windows is built with MSVC 2017 v141 x64)." )
	endif()

	# CloudCompare ships the 14.16 (VS 2017) C++ runtime next to CloudCompare.exe, and that copy
	# is the one the plugin gets at runtime. Code built by a newer toolset may need a newer runtime.
	# MSVC_VERSION 1910-1916 = v141.
	if( MSVC_VERSION GREATER 1916 )
		message( WARNING "${PROJECT_NAME}: compiler is newer than VS 2017 v141 (MSVC_VERSION=${MSVC_VERSION}). CloudCompare 2.13.2 ships the 14.16 C++ runtime; build with the v141 toolset (vcvarsall -vcvars_ver=14.16) or the plugin may fail to load or crash." )
	endif()

	# Qt only loads plugins built with the same major and an older-or-equal minor version.
	if( Qt5_VERSION VERSION_LESS 5.15 OR Qt5_VERSION VERSION_GREATER_EQUAL 5.16 )
		message( FATAL_ERROR "${PROJECT_NAME}: found Qt '${Qt5_VERSION}', but the installed CloudCompare uses Qt 5.15.2. Point QT5_ROOT_PATH at C:/Qt/5.15.2/msvc2019_64." )
	elseif( NOT Qt5_VERSION VERSION_EQUAL 5.15.2 )
		message( STATUS "${PROJECT_NAME}: Qt ${Qt5_VERSION} (CloudCompare uses 5.15.2; avoid Qt API added after 5.15.2)" )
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

	# Header-only linear algebra for the mesh analysis code (PCA, plane fitting, ...)
	find_package( Eigen3 3.4 CONFIG REQUIRED )
	target_link_libraries( ${PROJECT_NAME} Eigen3::Eigen )

	# ZIP reading (zlib's minizip). Static library from the overlay triplet
	# triplets/x64-windows-static-md-v141.cmake, so no extra DLL ships with the plugin.
	find_package( minizip CONFIG REQUIRED )
	target_link_libraries( ${PROJECT_NAME} $<IF:$<TARGET_EXISTS:MINIZIP::minizip>,MINIZIP::minizip,MINIZIP::minizipstatic> )
endif()
