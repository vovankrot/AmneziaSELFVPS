message("Client android ${CMAKE_ANDROID_ARCH_ABI} build")

set(APP_ANDROID_MIN_SDK 28)
set(ANDROID_PLATFORM "android-${APP_ANDROID_MIN_SDK}" CACHE STRING
    "The minimum API level supported by the application or library" FORCE)

# set QTP0002 policy: target properties that specify Android-specific paths may contain generator expressions
qt_policy(SET QTP0002 NEW)

set_target_properties(${PROJECT} PROPERTIES
    QT_ANDROID_VERSION_NAME ${CMAKE_PROJECT_VERSION}
    QT_ANDROID_VERSION_CODE ${APP_ANDROID_VERSION_CODE}
    QT_ANDROID_MIN_SDK_VERSION ${APP_ANDROID_MIN_SDK}
    QT_ANDROID_TARGET_SDK_VERSION 36
    QT_ANDROID_SDK_BUILD_TOOLS_REVISION 36.0.0
    QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/android
)

set(QT_ANDROID_MULTI_ABI_FORWARD_VARS "QT_NO_GLOBAL_APK_TARGET_PART_OF_ALL;CMAKE_BUILD_TYPE")

# We need to include qtprivate api's
# As QAndroidBinder is not yet implemented with a public api
# Check if Qt6::CorePrivate is available (may not be in all Qt versions/configurations)
if(TARGET Qt6::CorePrivate)
    set(LIBS ${LIBS} Qt6::CorePrivate)
endif()
set(LIBS ${LIBS} -ljnigraphics)

link_directories(${CMAKE_CURRENT_SOURCE_DIR}/platforms/android)

set(HEADERS ${HEADERS}
    ${CMAKE_CURRENT_SOURCE_DIR}/platforms/android/android_controller.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platforms/android/android_utils.h
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/android_vpnprotocol.h
    ${CMAKE_CURRENT_SOURCE_DIR}/core/installedAppsImageProvider.h
)

set(SOURCES ${SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/platforms/android/android_controller.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/platforms/android/android_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/android_vpnprotocol.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/core/installedAppsImageProvider.cpp
)

foreach(abi IN ITEMS ${QT_ANDROID_ABIS})
    # Prefer the fork's own AmneziaWG native, fall back to the submodule's.
    # client/3rd-prebuilt is a submodule pointing at Amnezia's repository, so a
    # binary dropped into its working tree cannot be committed here and is absent
    # from a fresh clone. deploy/prebuilt-selfvps is ours and holds the AWG3 build
    # (the submodule's libwg-go.so has no AWG3 support at all).
    # See deploy/prebuilt-selfvps/README.md.
    set(SELFVPS_LIBWG_GO ${CMAKE_CURRENT_SOURCE_DIR}/../deploy/prebuilt-selfvps/android/${abi}/libwg-go.so)
    if(EXISTS ${SELFVPS_LIBWG_GO})
        set(AMNEZIAWG_GO_LIB ${SELFVPS_LIBWG_GO})
        message(STATUS "AmneziaWG (${abi}): using SELFVPS AWG3 build")
    else()
        set(AMNEZIAWG_GO_LIB ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/amneziawg/android/${abi}/libwg-go.so)
        message(WARNING "AmneziaWG (${abi}): falling back to the submodule prebuilt, which has no AmneziaWG 3 support")
    endif()

    set_property(TARGET ${PROJECT} PROPERTY QT_ANDROID_EXTRA_LIBS
        ${AMNEZIAWG_GO_LIB}
        ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/openvpn/android/${abi}/libck-ovpn-plugin.so
        ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/openvpn/android/${abi}/libovpn3.so
        ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/openvpn/android/${abi}/libovpnutil.so
        ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/openvpn/android/${abi}/librsapss.so
        ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/openssl/android/${abi}/libcrypto_3.so
        ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/openssl/android/${abi}/libssl_3.so
        ${CMAKE_CURRENT_SOURCE_DIR}/3rd-prebuilt/3rd-prebuilt/libssh/android/${abi}/libssh.so
    )
endforeach()

set(SELFVPS_XRAY_AAR ${CMAKE_CURRENT_SOURCE_DIR}/../deploy/prebuilt-selfvps/android/libxray.aar)
if(EXISTS ${SELFVPS_XRAY_AAR})
    file(COPY ${SELFVPS_XRAY_AAR} DESTINATION ${CMAKE_CURRENT_SOURCE_DIR}/android/xray/libXray)
    message(STATUS "Xray: using SELFVPS core 26.10.21 AAR")
else()
    message(FATAL_ERROR "Missing audited SELFVPS Xray AAR: ${SELFVPS_XRAY_AAR}")
endif()
