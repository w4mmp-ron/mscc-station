# PortAudio for 32-bit Raspberry Pi OS Trixie (armhf, 64-bit time_t)

`libportaudio.so.2.0.0` built 2026-12-02 on mscc-zero2 (Pi Zero 2 W, Raspberry Pi OS 32-bit Trixie,
libasound2t64 1.2.14), same source and options as `../armhf` (PortAudio d1852d5,
`./configure --prefix=/usr/local --with-alsa --with-pulseaudio --without-jack`).

Why two 32-bit copies: Trixie armhf moved to 64-bit time_t (libasound2 -> libasound2t64). The Bookworm
build (`../armhf`) passes ALSA a 32-bit timestamp, ALSA writes a 64-bit one past it, and sdrcore-recv /
trans crash in PaUtil_BeginBufferProcessing. The armhf .deb ships both copies under
/usr/share/mscc/portaudio/time32 and time64; postinst links the right one into /usr/local/lib
(time64 when libasound2t64 is installed). After upgrading the OS from Bookworm to Trixie, reinstall mscc.
