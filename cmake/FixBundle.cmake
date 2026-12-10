#
# Post-process the app bundle that was created by macdeployqt:
#
# 1. Remove Qt plugins that depend on Qt modules we do not use (QtPdf, QtSvg and
#    QtVirtualKeyboard), since these modules are not copied into the bundle.
# 2. Remove the absolute (Homebrew) rpaths from the bundled libraries. Without this
#    step, libraries like OpenCV would load their dependencies from Homebrew instead
#    of the bundle, resulting in libraries (like OpenMP) that are loaded twice.
# 3. Ad-hoc sign the bundle again, because the steps above invalidate the signatures.
#
set(APP "${CMAKE_INSTALL_PREFIX}/Capture3.app")

file(REMOVE
        "${APP}/Contents/PlugIns/imageformats/libqpdf.dylib"
        "${APP}/Contents/PlugIns/iconengines/libqsvgicon.dylib"
        "${APP}/Contents/PlugIns/platforminputcontexts/libqtvirtualkeyboardplugin.dylib"
        )

file(GLOB_RECURSE LIBRARIES "${APP}/Contents/Frameworks/*.dylib" "${APP}/Contents/PlugIns/*.dylib" "${APP}/Contents/PlugIns/*.so")
foreach (LIBRARY ${LIBRARIES})
    if (IS_SYMLINK "${LIBRARY}")
        continue()
    endif ()
    execute_process(COMMAND otool -l "${LIBRARY}" OUTPUT_VARIABLE LOAD_COMMANDS)
    string(REGEX MATCHALL "path /[^\n]* \\(offset" RPATHS "${LOAD_COMMANDS}")
    list(REMOVE_DUPLICATES RPATHS)
    foreach (RPATH ${RPATHS})
        string(REGEX REPLACE "^path (.*) \\(offset$" "\\1" RPATH "${RPATH}")
        execute_process(COMMAND install_name_tool -delete_rpath "${RPATH}" "${LIBRARY}" ERROR_QUIET)
    endforeach ()
endforeach ()

execute_process(COMMAND codesign --force --deep --sign - "${APP}" COMMAND_ERROR_IS_FATAL ANY)
