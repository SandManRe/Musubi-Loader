file(SHA256 "${FILE}" HEX)
string(TOUPPER "${HEX}" HEX)
file(WRITE "${DEST}" "static constexpr char cleanupDigest[] = \"${HEX}\";\n")
