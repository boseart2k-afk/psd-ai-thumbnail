#pragma once
#include <windows.h>
#include <objidl.h>
#include <vector>

// Renders page 1 of a PDF (Illustrator .ai files saved with "Create PDF Compatible File")
// using the built-in Windows.Data.Pdf renderer. Output is PNG bytes whose longest side
// is `edge` pixels, on a white background.
// Fails (returns a failed HRESULT) for AI files without PDF-compatible content.
HRESULT RenderPdfFirstPagePng(IStream* stream, UINT edge, std::vector<BYTE>& png);
