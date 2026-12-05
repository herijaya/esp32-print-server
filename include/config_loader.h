#pragma once

// config.h berisi konfigurasi rahasia lokal dan tidak boleh masuk Git.
// Fresh clone tetap dapat dibangun menggunakan config.example.h, tetapi
// nilainya wajib diganti sebelum perangkat digunakan di production.
#if !defined(MAXSI_FORCE_EXAMPLE_CONFIG) && __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#warning "MAXsi: menggunakan config.example.h; buat include/config.h untuk production"
#endif

