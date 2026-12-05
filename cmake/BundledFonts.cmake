# Immutable OFL-licensed Japanese fonts, embedded in the executable for consistent
# metrics on every OS. Downloads happen only when the verified cache is absent.
set(HON_FONT_CACHE_DIR "${CMAKE_BINARY_DIR}/fonts" CACHE PATH "Verified bundled font cache (also usable offline)")
set(HON_FONT_SOURCE_REV "9710da1eacb3be272583c3224dcb70f9da6eadbb")
file(MAKE_DIRECTORY "${HON_FONT_CACHE_DIR}")
function(hon_fetch_font family source filename sha256)
  set(destination "${HON_FONT_CACHE_DIR}/${filename}")
  if(EXISTS "${destination}")
    file(SHA256 "${destination}" actual_hash)
    if(NOT actual_hash STREQUAL sha256)
      message(FATAL_ERROR "Bundled font checksum mismatch: ${destination}")
    endif()
  else()
    file(DOWNLOAD
      "https://raw.githubusercontent.com/google/fonts/${HON_FONT_SOURCE_REV}/ofl/${family}/${source}"
      "${destination}.download" EXPECTED_HASH "SHA256=${sha256}"
      TLS_VERIFY ON STATUS download_status TIMEOUT 180)
    list(GET download_status 0 download_code)
    if(NOT download_code EQUAL 0)
      message(FATAL_ERROR "Could not fetch ${filename}: ${download_status}. Supply a verified HON_FONT_CACHE_DIR for offline builds.")
    endif()
    file(RENAME "${destination}.download" "${destination}")
  endif()
  set(HON_FONT_FILES ${HON_FONT_FILES} "${destination}" PARENT_SCOPE)
endfunction()
hon_fetch_font(notosansjp "NotoSansJP%5Bwght%5D.ttf" NotoSansJP.ttf c2f3b4d463500a2ddcd3849cded1fceeb9fd6d1c32e6cbecd568453ba50fc68f)
hon_fetch_font(notoserifjp "NotoSerifJP%5Bwght%5D.ttf" NotoSerifJP.ttf 2fd527ba12b6a44ec30d796d633360da0aeba6c5d4af1304ce12bb4dc15a7dfc)
hon_fetch_font(delagothicone DelaGothicOne-Regular.ttf DelaGothicOne-Regular.ttf 4ff87a0965f1b0505e5a2c58424bc6ad3cff27e56a82f21c2fc9d6b0e3857ee2)
hon_fetch_font(yomogi Yomogi-Regular.ttf Yomogi-Regular.ttf ec280f473a03187292905618f24fdb08a6dcbf8620b52637e3b589fe745259b9)
qt_add_resources(hon_core bundled_fonts BIG_RESOURCES PREFIX "/fonts"
  BASE "${HON_FONT_CACHE_DIR}" FILES ${HON_FONT_FILES})
