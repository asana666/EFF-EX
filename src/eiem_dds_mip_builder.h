#pragma once
#include "eiem_dds_texture.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Generates and disk-caches full mipmap chains for single-mip (or partial-mip)
// Mod DDS textures (BC7, BC5, RGBA8) while preserving original mip 0 bytes verbatim.
// Enables Unity Texture2D native mipmap streaming (m_StreamingMipmaps=1) and makes
// mod_texture_max_size work cleanly without falling back to vanilla game textures.
namespace EiemDdsMipBuilder {

using EiemNativeInput::Bytes;
using EiemNativeInput::Le;
using EiemNativeInput::Sha;
using EiemNativeInput::Hex;

namespace Detail {

// Precompiled vs_5_0 fullscreen triangle emitting SV_Position + TEXCOORD0 uv.
static constexpr unsigned char kVsUvDxbc[680] = {
  0x44,0x58,0x42,0x43,0x16,0xb1,0xc7,0xd9,0xcb,0xd9,0xdc,0x25,0xb8,0xb9,0x47,0x26,
  0x95,0xa2,0xb6,0x90,0x01,0x00,0x00,0x00,0xa8,0x02,0x00,0x00,0x05,0x00,0x00,0x00,
  0x34,0x00,0x00,0x00,0x80,0x00,0x00,0x00,0xb4,0x00,0x00,0x00,0x0c,0x01,0x00,0x00,
  0x2c,0x02,0x00,0x00,0x52,0x44,0x45,0x46,0x44,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x1c,0x00,0x00,0x00,0x00,0x04,0xfe,0xff,
  0x00,0x81,0x00,0x00,0x1c,0x00,0x00,0x00,0x4d,0x69,0x63,0x72,0x6f,0x73,0x6f,0x66,
  0x74,0x20,0x28,0x52,0x29,0x20,0x48,0x4c,0x53,0x4c,0x20,0x53,0x68,0x61,0x64,0x65,
  0x72,0x20,0x43,0x6f,0x6d,0x70,0x69,0x6c,0x65,0x72,0x20,0x31,0x30,0x2e,0x31,0x00,
  0x49,0x53,0x47,0x4e,0x2c,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x08,0x00,0x00,0x00,
  0x20,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,0x53,0x56,0x5f,0x56,0x65,0x72,0x74,0x65,
  0x78,0x49,0x44,0x00,0x4f,0x53,0x47,0x4e,0x50,0x00,0x00,0x00,0x02,0x00,0x00,0x00,
  0x08,0x00,0x00,0x00,0x38,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
  0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0f,0x00,0x00,0x00,0x44,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
  0x03,0x0c,0x00,0x00,0x53,0x56,0x5f,0x50,0x6f,0x73,0x69,0x74,0x69,0x6f,0x6e,0x00,
  0x54,0x45,0x58,0x43,0x4f,0x4f,0x52,0x44,0x00,0xab,0xab,0xab,0x53,0x48,0x44,0x52,
  0x18,0x01,0x00,0x00,0x40,0x00,0x01,0x00,0x46,0x00,0x00,0x00,0x60,0x00,0x00,0x04,
  0x12,0x10,0x10,0x00,0x00,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x67,0x00,0x00,0x04,
  0xf2,0x20,0x10,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x65,0x00,0x00,0x03,
  0x32,0x20,0x10,0x00,0x01,0x00,0x00,0x00,0x68,0x00,0x00,0x02,0x01,0x00,0x00,0x00,
  0x29,0x00,0x00,0x07,0x12,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x0a,0x10,0x10,0x00,
  0x00,0x00,0x00,0x00,0x01,0x40,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x07,
  0x12,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x0a,0x00,0x10,0x00,0x00,0x00,0x00,0x00,
  0x01,0x40,0x00,0x00,0x02,0x00,0x00,0x00,0x01,0x00,0x00,0x07,0x42,0x00,0x10,0x00,
  0x00,0x00,0x00,0x00,0x0a,0x10,0x10,0x00,0x00,0x00,0x00,0x00,0x01,0x40,0x00,0x00,
  0x02,0x00,0x00,0x00,0x56,0x00,0x00,0x05,0x32,0x00,0x10,0x00,0x00,0x00,0x00,0x00,
  0x86,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x32,0x00,0x00,0x0f,0x32,0x20,0x10,0x00,
  0x00,0x00,0x00,0x00,0x46,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x02,0x40,0x00,0x00,
  0x00,0x00,0x00,0x40,0x00,0x00,0x00,0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x02,0x40,0x00,0x00,0x00,0x00,0x80,0xbf,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x36,0x00,0x00,0x05,0x32,0x20,0x10,0x00,0x01,0x00,0x00,0x00,
  0x46,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x36,0x00,0x00,0x08,0xc2,0x20,0x10,0x00,
  0x00,0x00,0x00,0x00,0x02,0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x3e,0x00,0x00,0x01,0x53,0x54,0x41,0x54,
  0x74,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x03,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x02,0x00,0x00,0x00,
  0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};

// Precompiled ps_5_0 bilinear sample: return srcTex.SampleLevel(samp, uv, 0);
static constexpr unsigned char kPsUvDxbc[584] = {
  0x44,0x58,0x42,0x43,0xc1,0x4e,0x4e,0x4d,0xf1,0x3b,0x1e,0xfd,0x71,0x55,0xa9,0x06,
  0x89,0xbf,0x9c,0x85,0x01,0x00,0x00,0x00,0x48,0x02,0x00,0x00,0x05,0x00,0x00,0x00,
  0x34,0x00,0x00,0x00,0xcc,0x00,0x00,0x00,0x24,0x01,0x00,0x00,0x58,0x01,0x00,0x00,
  0xcc,0x01,0x00,0x00,0x52,0x44,0x45,0x46,0x90,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x1c,0x00,0x00,0x00,0x00,0x04,0xff,0xff,
  0x00,0x81,0x00,0x00,0x68,0x00,0x00,0x00,0x5c,0x00,0x00,0x00,0x03,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x61,0x00,0x00,0x00,0x02,0x00,0x00,0x00,
  0x05,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x00,
  0x01,0x00,0x00,0x00,0x0d,0x00,0x00,0x00,0x73,0x61,0x6d,0x70,0x00,0x73,0x72,0x63,
  0x54,0x65,0x78,0x00,0x4d,0x69,0x63,0x72,0x6f,0x73,0x6f,0x66,0x74,0x20,0x28,0x52,
  0x29,0x20,0x48,0x4c,0x53,0x4c,0x20,0x53,0x68,0x61,0x64,0x65,0x72,0x20,0x43,0x6f,
  0x6d,0x70,0x69,0x6c,0x65,0x72,0x20,0x31,0x30,0x2e,0x31,0x00,0x49,0x53,0x47,0x4e,
  0x50,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x38,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x0f,0x00,0x00,0x00,0x44,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x03,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x03,0x03,0x00,0x00,0x53,0x56,0x5f,0x50,
  0x6f,0x73,0x69,0x74,0x69,0x6f,0x6e,0x00,0x54,0x45,0x58,0x43,0x4f,0x4f,0x52,0x44,
  0x00,0xab,0xab,0xab,0x4f,0x53,0x47,0x4e,0x2c,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
  0x08,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0f,0x00,0x00,0x00,0x53,0x56,0x5f,0x54,
  0x61,0x72,0x67,0x65,0x74,0x00,0xab,0xab,0x53,0x48,0x44,0x52,0x6c,0x00,0x00,0x00,
  0x40,0x00,0x00,0x00,0x1b,0x00,0x00,0x00,0x5a,0x00,0x00,0x03,0x00,0x60,0x10,0x00,
  0x00,0x00,0x00,0x00,0x58,0x18,0x00,0x04,0x00,0x70,0x10,0x00,0x00,0x00,0x00,0x00,
  0x55,0x55,0x00,0x00,0x62,0x10,0x00,0x03,0x32,0x10,0x10,0x00,0x01,0x00,0x00,0x00,
  0x65,0x00,0x00,0x03,0xf2,0x20,0x10,0x00,0x00,0x00,0x00,0x00,0x48,0x00,0x00,0x0b,
  0xf2,0x20,0x10,0x00,0x00,0x00,0x00,0x00,0x46,0x10,0x10,0x00,0x01,0x00,0x00,0x00,
  0x46,0x7e,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x60,0x10,0x00,0x00,0x00,0x00,0x00,
  0x01,0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x3e,0x00,0x00,0x01,0x53,0x54,0x41,0x54,
  0x74,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};

struct GpuDecoder {
  std::mutex mutex;
  bool attempted = false;
  bool ready = false;
  Microsoft::WRL::ComPtr<ID3D11Device> dev;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> vs;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> ps;
  Microsoft::WRL::ComPtr<ID3D11SamplerState> samp;
  Microsoft::WRL::ComPtr<ID3D11RasterizerState> rast;

  bool EnsureLocked(const char** failStep = nullptr, HRESULT* failHr = nullptr) {
    if (ready) return true;
    if (attempted) return false;
    attempted = true;
    auto fail = [&](const char* s, HRESULT h) { if (failStep) *failStep = s; if (failHr) *failHr = h; return false; };
    HMODULE mod = LoadLibraryA("d3d11.dll");
    if (!mod) return fail("LoadLibrary", E_FAIL);
    auto createDevice = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(GetProcAddress(mod, "D3D11CreateDevice"));
    if (!createDevice) return fail("GetProcAddress", E_FAIL);
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL obtained{};
    HRESULT hr = createDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 3,
                              D3D11_SDK_VERSION, &dev, &obtained, &ctx);
    if (FAILED(hr) || !dev || !ctx) {
      dev.Reset(); ctx.Reset();
      hr = createDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 3,
                        D3D11_SDK_VERSION, &dev, &obtained, &ctx);
      if (FAILED(hr) || !dev || !ctx) return fail("CreateDevice", hr);
    }
    if (FAILED(hr = dev->CreateVertexShader(kVsUvDxbc, sizeof(kVsUvDxbc), nullptr, &vs))) return fail("CreateVS", hr);
    if (FAILED(hr = dev->CreatePixelShader(kPsUvDxbc, sizeof(kPsUvDxbc), nullptr, &ps))) return fail("CreatePS", hr);
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxAnisotropy = 1;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(hr = dev->CreateSamplerState(&sd, &samp))) return fail("CreateSampler", hr);
    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(hr = dev->CreateRasterizerState(&rd, &rast))) return fail("CreateRast", hr);
    ready = true;
    return true;
  }

  // Hardware-decodes one BC7/BC5/RGBA8 mip level and bilinearly downsamples it to dstW x dstH RGBA8.
  bool DecodeAndDownsample(const unsigned char* srcData, unsigned srcW, unsigned srcH,
                           unsigned format, bool linear, unsigned dstW, unsigned dstH,
                           std::vector<unsigned char>& outRgba) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!EnsureLocked()) return false;
    DXGI_FORMAT srcFmt = DXGI_FORMAT_UNKNOWN;
    DXGI_FORMAT rtFmt = DXGI_FORMAT_R8G8B8A8_UNORM;
    UINT srcPitch = 0;
    if (format == 25) {
      srcFmt = linear ? DXGI_FORMAT_BC7_UNORM : DXGI_FORMAT_BC7_UNORM_SRGB;
      rtFmt = linear ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
      srcPitch = ((srcW + 3u) / 4u) * 16u;
    } else if (format == 27) {
      srcFmt = DXGI_FORMAT_BC5_UNORM;
      rtFmt = DXGI_FORMAT_R8G8B8A8_UNORM;
      srcPitch = ((srcW + 3u) / 4u) * 16u;
    } else if (format == 4) {
      srcFmt = linear ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
      rtFmt = srcFmt;
      srcPitch = srcW * 4u;
    } else {
      return false;
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width = srcW; td.Height = srcH; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = srcFmt; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{ srcData, srcPitch, 0 };
    Microsoft::WRL::ComPtr<ID3D11Texture2D> srcTex;
    if (FAILED(dev->CreateTexture2D(&td, &init, &srcTex))) return false;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
    if (FAILED(dev->CreateShaderResourceView(srcTex.Get(), nullptr, &srv))) return false;

    D3D11_TEXTURE2D_DESC rtd{};
    rtd.Width = dstW; rtd.Height = dstH; rtd.MipLevels = 1; rtd.ArraySize = 1;
    rtd.Format = rtFmt; rtd.SampleDesc.Count = 1;
    rtd.Usage = D3D11_USAGE_DEFAULT; rtd.BindFlags = D3D11_BIND_RENDER_TARGET;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> rtTex;
    if (FAILED(dev->CreateTexture2D(&rtd, nullptr, &rtTex))) return false;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
    if (FAILED(dev->CreateRenderTargetView(rtTex.Get(), nullptr, &rtv))) return false;

    D3D11_TEXTURE2D_DESC stg{};
    stg.Width = dstW; stg.Height = dstH; stg.MipLevels = 1; stg.ArraySize = 1;
    stg.Format = rtFmt; stg.SampleDesc.Count = 1;
    stg.Usage = D3D11_USAGE_STAGING; stg.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> stgTex;
    if (FAILED(dev->CreateTexture2D(&stg, nullptr, &stgTex))) return false;

    D3D11_VIEWPORT vp{ 0.0f, 0.0f, float(dstW), float(dstH), 0.0f, 1.0f };
    ID3D11RenderTargetView* rtvs[1] = { rtv.Get() };
    ID3D11ShaderResourceView* srvs[1] = { srv.Get() };
    ID3D11SamplerState* samps[1] = { samp.Get() };
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs.Get(), nullptr, 0);
    ctx->PSSetShader(ps.Get(), nullptr, 0);
    ctx->PSSetShaderResources(0, 1, srvs);
    ctx->PSSetSamplers(0, 1, samps);
    ctx->RSSetState(rast.Get());
    ctx->RSSetViewports(1, &vp);
    ctx->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    ctx->OMSetRenderTargets(1, rtvs, nullptr);
    ctx->Draw(3, 0);

    ID3D11ShaderResourceView* nullSrvs[1] = { nullptr };
    ID3D11RenderTargetView* nullRtvs[1] = { nullptr };
    ctx->PSSetShaderResources(0, 1, nullSrvs);
    ctx->OMSetRenderTargets(1, nullRtvs, nullptr);

    ctx->CopyResource(stgTex.Get(), rtTex.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(ctx->Map(stgTex.Get(), 0, D3D11_MAP_READ, 0, &mapped)) || !mapped.pData) return false;
    outRgba.resize(size_t(dstW) * dstH * 4u);
    const unsigned char* srcRow = static_cast<const unsigned char*>(mapped.pData);
    for (unsigned y = 0; y < dstH; ++y) {
      std::memcpy(outRgba.data() + size_t(y) * dstW * 4u, srcRow + size_t(y) * mapped.RowPitch, size_t(dstW) * 4u);
    }
    ctx->Unmap(stgTex.Get(), 0);
    return true;
  }
};

inline GpuDecoder& Decoder() {
  static GpuDecoder instance;
  return instance;
}

struct SrgbLuts {
  std::array<float, 256> toLinear{};
  std::array<unsigned char, 4096> toSrgb{};
  SrgbLuts() {
    for (int i = 0; i < 256; ++i) {
      float s = float(i) / 255.0f;
      toLinear[size_t(i)] = (s <= 0.04045f) ? (s / 12.92f) : std::pow((s + 0.055f) / 1.055f, 2.4f);
    }
    for (int i = 0; i < 4096; ++i) {
      float l = float(i) / 4095.0f;
      float s = (l <= 0.0031308f) ? (l * 12.92f) : (1.055f * std::pow(l, 1.0f / 2.4f) - 0.055f);
      int v = int(std::lround(std::clamp(s, 0.0f, 1.0f) * 255.0f));
      toSrgb[size_t(i)] = static_cast<unsigned char>(v);
    }
  }
  inline unsigned char FromLinear(float l) const {
    int idx = int(std::clamp(l, 0.0f, 1.0f) * 4095.0f + 0.5f);
    return toSrgb[size_t(idx)];
  }
};

inline const SrgbLuts& Luts() {
  static const SrgbLuts instance;
  return instance;
}

inline void DownsampleRgba2x2(const unsigned char* src, unsigned srcW, unsigned srcH,
                              bool linear, std::vector<unsigned char>& dst,
                              unsigned& dstW, unsigned& dstH) {
  dstW = std::max(1u, srcW / 2u);
  dstH = std::max(1u, srcH / 2u);
  dst.resize(size_t(dstW) * dstH * 4u);
  const auto& lut = Luts();
  for (unsigned y = 0; y < dstH; ++y) {
    const unsigned sy0 = std::min(y * 2u, srcH - 1u);
    const unsigned sy1 = std::min(y * 2u + 1u, srcH - 1u);
    const unsigned char* r0 = src + size_t(sy0) * srcW * 4u;
    const unsigned char* r1 = src + size_t(sy1) * srcW * 4u;
    unsigned char* out = dst.data() + size_t(y) * dstW * 4u;
    for (unsigned x = 0; x < dstW; ++x) {
      const unsigned sx0 = std::min(x * 2u, srcW - 1u) * 4u;
      const unsigned sx1 = std::min(x * 2u + 1u, srcW - 1u) * 4u;
      const unsigned char* p00 = r0 + sx0;
      const unsigned char* p10 = r0 + sx1;
      const unsigned char* p01 = r1 + sx0;
      const unsigned char* p11 = r1 + sx1;
      if (linear) {
        out[0] = static_cast<unsigned char>((unsigned(p00[0]) + p10[0] + p01[0] + p11[0] + 2u) >> 2);
        out[1] = static_cast<unsigned char>((unsigned(p00[1]) + p10[1] + p01[1] + p11[1] + 2u) >> 2);
        out[2] = static_cast<unsigned char>((unsigned(p00[2]) + p10[2] + p01[2] + p11[2] + 2u) >> 2);
      } else {
        float lr = 0.25f * (lut.toLinear[p00[0]] + lut.toLinear[p10[0]] + lut.toLinear[p01[0]] + lut.toLinear[p11[0]]);
        float lg = 0.25f * (lut.toLinear[p00[1]] + lut.toLinear[p10[1]] + lut.toLinear[p01[1]] + lut.toLinear[p11[1]]);
        float lb = 0.25f * (lut.toLinear[p00[2]] + lut.toLinear[p10[2]] + lut.toLinear[p01[2]] + lut.toLinear[p11[2]]);
        out[0] = lut.FromLinear(lr);
        out[1] = lut.FromLinear(lg);
        out[2] = lut.FromLinear(lb);
      }
      out[3] = static_cast<unsigned char>((unsigned(p00[3]) + p10[3] + p01[3] + p11[3] + 2u) >> 2);
      out += 4;
    }
  }
}

// Encodes one 4x4 single-channel block in BC4U (8 bytes).
inline void EncodeBc4Block(const unsigned char vals[16], unsigned char out[8]) {
  unsigned char lo = 255, hi = 0;
  for (int i = 0; i < 16; ++i) {
    if (vals[i] < lo) lo = vals[i];
    if (vals[i] > hi) hi = vals[i];
  }
  out[0] = hi;
  out[1] = lo;
  if (hi == lo) {
    std::memset(out + 2, 0, 6);
    return;
  }
  // 8-value palette when a0 > a1:
  // idx 0: a0, 1: a1, 2..7: ((7-k)*a0 + (k-1)*a1)/7 for k=1..6
  int pal[8];
  pal[0] = hi;
  pal[1] = lo;
  for (int k = 1; k <= 6; ++k) pal[k + 1] = ((7 - k) * int(hi) + k * int(lo) + 3) / 7;
  uint64_t bits = 0;
  const float invSpan = 7.0f / float(hi - lo);
  for (int i = 0; i < 16; ++i) {
    int v = vals[i];
    // Map linear ramp [hi..lo] -> step [0..7] then remap to BC4 index order
    int step = int(float(hi - v) * invSpan + 0.5f);
    if (step < 0) step = 0;
    else if (step > 7) step = 7;
    static constexpr int kStepToIdx[8] = { 0, 2, 3, 4, 5, 6, 7, 1 };
    int best = kStepToIdx[step];
    int bestErr = std::abs(v - pal[best]);
    if (step > 0) {
      int cand = kStepToIdx[step - 1];
      int err = std::abs(v - pal[cand]);
      if (err < bestErr) { bestErr = err; best = cand; }
    }
    if (step < 7) {
      int cand = kStepToIdx[step + 1];
      int err = std::abs(v - pal[cand]);
      if (err < bestErr) { best = cand; }
    }
    bits |= (uint64_t(best & 7) << (3 * i));
  }
  for (int b = 0; b < 6; ++b) out[2 + b] = static_cast<unsigned char>((bits >> (8 * b)) & 0xffu);
}

inline void EncodeBc5Level(const unsigned char* rgba, unsigned w, unsigned h, std::vector<unsigned char>& out) {
  const unsigned bxCount = std::max(1u, (w + 3u) / 4u);
  const unsigned byCount = std::max(1u, (h + 3u) / 4u);
  const size_t start = out.size();
  out.resize(start + size_t(bxCount) * byCount * 16u);
  unsigned char* dst = out.data() + start;
  for (unsigned by = 0; by < byCount; ++by) {
    for (unsigned bx = 0; bx < bxCount; ++bx) {
      unsigned char rVals[16], gVals[16];
      for (unsigned py = 0; py < 4u; ++py) {
        const unsigned sy = std::min(by * 4u + py, h - 1u);
        const unsigned char* row = rgba + size_t(sy) * w * 4u;
        for (unsigned px = 0; px < 4u; ++px) {
          const unsigned sx = std::min(bx * 4u + px, w - 1u);
          const unsigned char* p = row + size_t(sx) * 4u;
          rVals[py * 4u + px] = p[0];
          gVals[py * 4u + px] = p[1];
        }
      }
      EncodeBc4Block(rVals, dst);
      EncodeBc4Block(gVals, dst + 8);
      dst += 16;
    }
  }
}

// Official BC7 4-bit interpolation weights (mode 6).
static constexpr int kBc7Weight4[16] = { 0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64 };

// Encodes one 4x4 RGBA8 block as a spec-compliant BC7 Mode 6 block (16 bytes):
// 1 subset, 7-bit RGBA endpoints + unique P0/P1 bits -> full 8-bit endpoint precision + 4-bit indices.
inline void EncodeBc7Mode6Block(const unsigned char px[16][4], unsigned char out[16]) {
  unsigned char cMin[4] = { 255, 255, 255, 255 };
  unsigned char cMax[4] = { 0, 0, 0, 0 };
  float mean[4] = { 0, 0, 0, 0 };
  for (int i = 0; i < 16; ++i) {
    for (int c = 0; c < 4; ++c) {
      unsigned char v = px[i][c];
      if (v < cMin[c]) cMin[c] = v;
      if (v > cMax[c]) cMax[c] = v;
      mean[c] += float(v);
    }
  }
  for (int c = 0; c < 4; ++c) mean[c] *= (1.0f / 16.0f);

  // Fast path: uniform block -> exact 0-error encoding.
  if (cMin[0] == cMax[0] && cMin[1] == cMax[1] && cMin[2] == cMax[2] && cMin[3] == cMax[3]) {
    const uint64_t r7 = cMin[0] >> 1, g7 = cMin[1] >> 1, b7 = cMin[2] >> 1, a7 = cMin[3] >> 1;
    // Choose P0 = P1 = majority LSB (exact if all LSBs match; else P0=0, P1=1 and pick exact/closest).
    uint64_t bestLo = 0, bestHi = 0;
    int bestErr = 1 << 30;
    for (int p0 = 0; p0 <= 1; ++p0) {
      int e0[4];
      int err = 0;
      for (int c = 0; c < 4; ++c) {
        int q = std::clamp((int(cMin[c]) - p0 + 1) >> 1, 0, 127);
        e0[c] = (q << 1) | p0;
        int d = int(cMin[c]) - e0[c];
        err += d * d;
      }
      if (err < bestErr) {
        bestErr = err;
        uint64_t q0 = uint64_t(e0[0] >> 1), q1 = uint64_t(e0[1] >> 1),
                 q2 = uint64_t(e0[2] >> 1), q3 = uint64_t(e0[3] >> 1);
        bestLo = (uint64_t(1) << 6)
          | (q0 << 7) | (q0 << 14)
          | (q1 << 21) | (q1 << 28)
          | (q2 << 35) | (q2 << 42)
          | (q3 << 49) | (q3 << 56)
          | (uint64_t(p0) << 63);
        bestHi = uint64_t(p0); // bit 64 = P1, all indices = 0
      }
    }
    (void)r7; (void)g7; (void)b7; (void)a7;
    std::memcpy(out, &bestLo, 8);
    std::memcpy(out + 8, &bestHi, 8);
    return;
  }

  // Principal axis in 4D RGBA space (covariance + 2 power iterations).
  float cov[4][4] = {};
  float axis[4] = {
    float(cMax[0] - cMin[0]), float(cMax[1] - cMin[1]),
    float(cMax[2] - cMin[2]), float(cMax[3] - cMin[3])
  };
  for (int i = 0; i < 16; ++i) {
    float d[4] = { px[i][0] - mean[0], px[i][1] - mean[1], px[i][2] - mean[2], px[i][3] - mean[3] };
    for (int r = 0; r < 4; ++r)
      for (int c = r; c < 4; ++c) cov[r][c] += d[r] * d[c];
  }
  for (int r = 1; r < 4; ++r)
    for (int c = 0; c < r; ++c) cov[r][c] = cov[c][r];
  for (int it = 0; it < 2; ++it) {
    float next[4] = { 0, 0, 0, 0 };
    for (int r = 0; r < 4; ++r)
      for (int c = 0; c < 4; ++c) next[r] += cov[r][c] * axis[c];
    float n2 = next[0] * next[0] + next[1] * next[1] + next[2] * next[2] + next[3] * next[3];
    if (n2 > 1e-6f) {
      float invN = 1.0f / std::sqrt(n2);
      for (int c = 0; c < 4; ++c) axis[c] = next[c] * invN;
    }
  }
  float axisLen = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2] + axis[3] * axis[3]);
  if (axisLen > 1e-6f) {
    float inv = 1.0f / axisLen;
    for (int c = 0; c < 4; ++c) axis[c] *= inv;
  } else {
    axis[0] = 1.0f; axis[1] = axis[2] = axis[3] = 0.0f;
  }

  float tMin = 1e30f, tMax = -1e30f;
  int iMin = 0, iMax = 0;
  float proj[16];
  for (int i = 0; i < 16; ++i) {
    float t = (px[i][0] - mean[0]) * axis[0] + (px[i][1] - mean[1]) * axis[1] +
              (px[i][2] - mean[2]) * axis[2] + (px[i][3] - mean[3]) * axis[3];
    proj[i] = t;
    if (t < tMin) { tMin = t; iMin = i; }
    if (t > tMax) { tMax = t; iMax = i; }
  }
  float e0f[4], e1f[4];
  for (int c = 0; c < 4; ++c) {
    e0f[c] = float(px[iMin][c]);
    e1f[c] = float(px[iMax][c]);
  }

  // 1 least-squares refinement step on continuous endpoints.
  {
    float dir[4] = { e1f[0] - e0f[0], e1f[1] - e0f[1], e1f[2] - e0f[2], e1f[3] - e0f[3] };
    float d2 = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2] + dir[3] * dir[3];
    if (d2 > 1e-4f) {
      float invD2 = 15.0f / d2;
      float aa = 0, ab = 0, bb = 0;
      float at[4] = {}, bt[4] = {};
      for (int i = 0; i < 16; ++i) {
        float dot = (px[i][0] - e0f[0]) * dir[0] + (px[i][1] - e0f[1]) * dir[1] +
                    (px[i][2] - e0f[2]) * dir[2] + (px[i][3] - e0f[3]) * dir[3];
        int idx = std::clamp(int(dot * invD2 + 0.5f), 0, 15);
        float w1 = float(kBc7Weight4[idx]) * (1.0f / 64.0f);
        float w0 = 1.0f - w1;
        aa += w0 * w0;
        ab += w0 * w1;
        bb += w1 * w1;
        for (int c = 0; c < 4; ++c) {
          at[c] += w0 * float(px[i][c]);
          bt[c] += w1 * float(px[i][c]);
        }
      }
      float det = aa * bb - ab * ab;
      if (std::fabs(det) > 1e-4f) {
        float invDet = 1.0f / det;
        for (int c = 0; c < 4; ++c) {
          e0f[c] = std::clamp((bb * at[c] - ab * bt[c]) * invDet, 0.0f, 255.0f);
          e1f[c] = std::clamp((aa * bt[c] - ab * at[c]) * invDet, 0.0f, 255.0f);
        }
      }
    }
  }

  // Test all 4 (P0, P1) parity combinations and pick minimum RGBA squared error.
  int bestErr = 1 << 30;
  int bestQ0[4] = {}, bestQ1[4] = {}, bestP0 = 0, bestP1 = 0;
  int bestIdx[16] = {};

  for (int p0 = 0; p0 <= 1; ++p0) {
    int q0[4], r0[4];
    for (int c = 0; c < 4; ++c) {
      q0[c] = std::clamp((int(e0f[c] + 0.5f) - p0 + 1) >> 1, 0, 127);
      r0[c] = (q0[c] << 1) | p0;
    }
    for (int p1 = 0; p1 <= 1; ++p1) {
      int q1[4], r1[4];
      for (int c = 0; c < 4; ++c) {
        q1[c] = std::clamp((int(e1f[c] + 0.5f) - p1 + 1) >> 1, 0, 127);
        r1[c] = (q1[c] << 1) | p1;
      }
      int pal[16][4];
      for (int k = 0; k < 16; ++k) {
        const int w = kBc7Weight4[k], iw = 64 - w;
        for (int c = 0; c < 4; ++c) pal[k][c] = (iw * r0[c] + w * r1[c] + 32) >> 6;
      }
      const int dr = r1[0] - r0[0], dg = r1[1] - r0[1], db = r1[2] - r0[2], da = r1[3] - r0[3];
      const int denom = dr * dr + dg * dg + db * db + da * da;
      const float invDenom = (denom > 0) ? (15.0f / float(denom)) : 0.0f;
      int curErr = 0;
      int curIdx[16];
      for (int i = 0; i < 16; ++i) {
        int est = 0;
        if (denom > 0) {
          int dot = (int(px[i][0]) - r0[0]) * dr + (int(px[i][1]) - r0[1]) * dg +
                    (int(px[i][2]) - r0[2]) * db + (int(px[i][3]) - r0[3]) * da;
          est = std::clamp(int(float(dot) * invDenom + 0.5f), 0, 15);
        }
        int bestK = est;
        int eBest = 1 << 30;
        const int kLo = std::max(0, est - 1);
        const int kHi = std::min(15, est + 1);
        for (int k = kLo; k <= kHi; ++k) {
          int e0 = int(px[i][0]) - pal[k][0];
          int e1 = int(px[i][1]) - pal[k][1];
          int e2 = int(px[i][2]) - pal[k][2];
          int e3 = int(px[i][3]) - pal[k][3];
          int err = e0 * e0 + e1 * e1 + e2 * e2 + e3 * e3;
          if (err < eBest) { eBest = err; bestK = k; }
        }
        curIdx[i] = bestK;
        curErr += eBest;
        if (curErr >= bestErr) break;
      }
      if (curErr < bestErr) {
        bestErr = curErr;
        bestP0 = p0; bestP1 = p1;
        for (int c = 0; c < 4; ++c) { bestQ0[c] = q0[c]; bestQ1[c] = q1[c]; }
        std::memcpy(bestIdx, curIdx, sizeof(curIdx));
      }
    }
  }

  // Mode 6 anchor index constraint: bestIdx[0] must have MSB == 0 (value 0..7).
  if (bestIdx[0] >= 8) {
    for (int c = 0; c < 4; ++c) std::swap(bestQ0[c], bestQ1[c]);
    std::swap(bestP0, bestP1);
    for (int i = 0; i < 16; ++i) bestIdx[i] = 15 - bestIdx[i];
  }

  uint64_t lo = (uint64_t(1) << 6)
    | (uint64_t(bestQ0[0] & 0x7f) << 7)
    | (uint64_t(bestQ1[0] & 0x7f) << 14)
    | (uint64_t(bestQ0[1] & 0x7f) << 21)
    | (uint64_t(bestQ1[1] & 0x7f) << 28)
    | (uint64_t(bestQ0[2] & 0x7f) << 35)
    | (uint64_t(bestQ1[2] & 0x7f) << 42)
    | (uint64_t(bestQ0[3] & 0x7f) << 49)
    | (uint64_t(bestQ1[3] & 0x7f) << 56)
    | (uint64_t(bestP0 & 1) << 63);

  uint64_t hi = uint64_t(bestP1 & 1)
    | (uint64_t(bestIdx[0] & 7) << 1);
  for (int i = 1; i < 16; ++i) {
    hi |= (uint64_t(bestIdx[i] & 0xf) << (4 * i));
  }
  std::memcpy(out, &lo, 8);
  std::memcpy(out + 8, &hi, 8);
}

inline void EncodeBc7Level(const unsigned char* rgba, unsigned w, unsigned h, std::vector<unsigned char>& out) {
  const unsigned bxCount = std::max(1u, (w + 3u) / 4u);
  const unsigned byCount = std::max(1u, (h + 3u) / 4u);
  const size_t start = out.size();
  out.resize(start + size_t(bxCount) * byCount * 16u);
  unsigned char* dstBase = out.data() + start;
  auto encodeRows = [&](unsigned yBegin, unsigned yEnd) {
    for (unsigned by = yBegin; by < yEnd; ++by) {
      unsigned char* dst = dstBase + size_t(by) * bxCount * 16u;
      for (unsigned bx = 0; bx < bxCount; ++bx) {
        unsigned char block[16][4];
        for (unsigned py = 0; py < 4u; ++py) {
          const unsigned sy = std::min(by * 4u + py, h - 1u);
          const unsigned char* row = rgba + size_t(sy) * w * 4u;
          for (unsigned px = 0; px < 4u; ++px) {
            const unsigned sx = std::min(bx * 4u + px, w - 1u);
            std::memcpy(block[py * 4u + px], row + size_t(sx) * 4u, 4);
          }
        }
        EncodeBc7Mode6Block(block, dst);
        dst += 16;
      }
    }
  };
  const unsigned hw = std::thread::hardware_concurrency();
  const unsigned threads = (byCount >= 64u && hw > 1u) ? std::min(std::min(hw, 8u), byCount / 32u) : 1u;
  if (threads <= 1u) {
    encodeRows(0u, byCount);
    return;
  }
  std::vector<std::thread> workers;
  workers.reserve(threads - 1u);
  for (unsigned t = 0; t + 1u < threads; ++t) {
    const unsigned y0 = (byCount * t) / threads;
    const unsigned y1 = (byCount * (t + 1u)) / threads;
    workers.emplace_back(encodeRows, y0, y1);
  }
  encodeRows((byCount * (threads - 1u)) / threads, byCount);
  for (auto& worker : workers) worker.join();
}

inline std::filesystem::path CacheDirectory() {
  static std::filesystem::path dir;
  static std::once_flag once;
  std::call_once(once, []() {
    HMODULE self = nullptr;
    wchar_t buf[MAX_PATH] = {};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&CacheDirectory), &self) &&
        self && GetModuleFileNameW(self, buf, MAX_PATH)) {
      dir = std::filesystem::path(buf).parent_path() / L".eff_mip_cache";
    } else {
      dir = std::filesystem::path(L"plugin") / L".eff_mip_cache";
    }
  });
  return dir;
}

inline std::string CacheKey(const std::filesystem::path& srcPath, const Bytes& header,
                            size_t fileSize, bool effectiveLinear) {
  std::error_code ec;
  const auto mtime = std::filesystem::last_write_time(srcPath, ec);
  const int64_t ticks = ec ? 0 : int64_t(mtime.time_since_epoch().count());
  std::string buf = "eff-dds-mip-v1|";
  buf += srcPath.filename().u8string();
  buf += "|" + std::to_string(fileSize) + "|" + std::to_string(ticks) + "|" + (effectiveLinear ? "L" : "S") + "|";
  Bytes raw(buf.begin(), buf.end());
  raw.insert(raw.end(), header.begin(), header.end());
  auto digest = Sha(raw.data(), raw.size());
  auto hex = Hex(digest.data(), digest.size());
  return hex.substr(0, 32);
}

} // namespace Detail

// Returns true if a DDS file is a candidate for automatic full mipmap chain generation.
inline bool NeedsFullMipChain(const EiemDdsTexture::Layout& layout) {
  if (layout.width < 64u || layout.height < 64u) return false;
  if (layout.format != 4u && layout.format != 25u && layout.format != 27u) return false;
  if (layout.format != 4u && ((layout.width & 3u) != 0 || (layout.height & 3u) != 0)) return false;
  unsigned fullMips = 1u;
  for (unsigned n = std::max(layout.width, layout.height); n > 1u; n >>= 1) ++fullMips;
  return layout.mips < fullMips;
}

// Ensures a full mipmap chain DDS exists in the disk cache, preserving all original mips
// verbatim and encoding only missing lower mips. Returns the cached path on success, or empty on failure.
inline std::filesystem::path EnsureFullMipChain(const std::filesystem::path& srcPath,
                                                const Bytes& srcHeader,
                                                const EiemDdsTexture::Layout& original,
                                                size_t srcFileSize,
                                                bool effectiveLinear,
                                                void (*log)(const char*, ...) = nullptr) noexcept {
  try {
    if (!NeedsFullMipChain(original)) return {};
    const auto cacheDir = Detail::CacheDirectory();
    std::error_code ec;
    std::filesystem::create_directories(cacheDir, ec);
    if (ec) return {};

    const auto key = Detail::CacheKey(srcPath, srcHeader, srcFileSize, effectiveLinear);
    const auto cachedPath = cacheDir / (key + ".dds");

    unsigned fullMips = 1u;
    for (unsigned n = std::max(original.width, original.height); n > 1u; n >>= 1) ++fullMips;

    // Fast path: reuse validated cached DDS on disk.
    if (std::filesystem::is_regular_file(cachedPath, ec) && !ec) {
      const auto cachedSize = std::filesystem::file_size(cachedPath, ec);
      if (!ec && cachedSize >= 148u) {
        std::ifstream in(cachedPath, std::ios::binary);
        if (in) {
          Bytes ch(148);
          in.read(reinterpret_cast<char*>(ch.data()), std::streamsize(ch.size()));
          if (in.gcount() == 148) {
            try {
              const auto parsed = EiemDdsTexture::Parse(ch, size_t(cachedSize));
              if (parsed.width == original.width && parsed.height == original.height &&
                  parsed.format == original.format && parsed.mips == fullMips) {
                return cachedPath;
              }
            } catch (...) {}
          }
        }
      }
    }

    // Read original pixel payload (all existing mips verbatim).
    std::ifstream srcIn(srcPath, std::ios::binary);
    if (!srcIn) return {};
    srcIn.seekg(std::streamoff(original.offset), std::ios::beg);
    std::vector<unsigned char> origPixels(original.bytes);
    srcIn.read(reinterpret_cast<char*>(origPixels.data()), std::streamsize(origPixels.size()));
    if (size_t(srcIn.gcount()) != origPixels.size()) return {};
    srcIn.close();

    // Locate the last existing mip in origPixels.
    size_t lastMipOff = 0;
    unsigned lastW = original.width, lastH = original.height;
    for (unsigned m = 0; m + 1u < original.mips; ++m) {
      lastMipOff += EiemDdsTexture::MipBytes(lastW, lastH, 1u, original.format);
      lastW = std::max(1u, lastW / 2u);
      lastH = std::max(1u, lastH / 2u);
    }
    const unsigned firstNewW = std::max(1u, lastW / 2u);
    const unsigned firstNewH = std::max(1u, lastH / 2u);

    // Decode last existing mip directly downsampled to (firstNewW x firstNewH) RGBA8.
    std::vector<unsigned char> curRgba;
    if (original.format == 4u) {
      unsigned dummyW = 0, dummyH = 0;
      Detail::DownsampleRgba2x2(origPixels.data() + lastMipOff, lastW, lastH,
                                effectiveLinear, curRgba, dummyW, dummyH);
    } else {
      if (!Detail::Decoder().DecodeAndDownsample(origPixels.data() + lastMipOff, lastW, lastH,
                                                 original.format, effectiveLinear,
                                                 firstNewW, firstNewH, curRgba)) {
        return {};
      }
    }

    // Encode all missing lower mips (original.mips .. fullMips-1).
    std::vector<unsigned char> extraMips;
    extraMips.reserve(EiemDdsTexture::MipBytes(firstNewW, firstNewH, fullMips - original.mips, original.format));
    unsigned curW = firstNewW, curH = firstNewH;
    for (unsigned m = original.mips; m < fullMips; ++m) {
      if (original.format == 4u) {
        extraMips.insert(extraMips.end(), curRgba.begin(), curRgba.end());
      } else if (original.format == 27u) {
        Detail::EncodeBc5Level(curRgba.data(), curW, curH, extraMips);
      } else if (original.format == 25u) {
        Detail::EncodeBc7Level(curRgba.data(), curW, curH, extraMips);
      }
      if (m + 1u < fullMips) {
        std::vector<unsigned char> nextRgba;
        unsigned nextW = 0, nextH = 0;
        Detail::DownsampleRgba2x2(curRgba.data(), curW, curH, effectiveLinear, nextRgba, nextW, nextH);
        curRgba.swap(nextRgba);
        curW = nextW; curH = nextH;
      }
    }

    Bytes header = EiemDdsTexture::Header(original.width, original.height, fullMips, original.format, effectiveLinear);
    // Preserve original DX10 alpha mode if present.
    if (original.offset == 148u && srcHeader.size() >= 148u) {
      std::memcpy(header.data() + 144, srcHeader.data() + 144, 4);
    }

    const size_t totalBytes = header.size() + origPixels.size() + extraMips.size();
    const auto parsed = EiemDdsTexture::Parse(header, totalBytes);
    if (parsed.bytes != origPixels.size() + extraMips.size()) return {};

    // Atomic temp write + rename (safe across concurrent threads).
    const auto tmpPath = cacheDir / (key + "." + std::to_string(GetCurrentThreadId()) + ".tmp");
    {
      std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
      if (!out) return {};
      out.write(reinterpret_cast<const char*>(header.data()), std::streamsize(header.size()));
      out.write(reinterpret_cast<const char*>(origPixels.data()), std::streamsize(origPixels.size()));
      out.write(reinterpret_cast<const char*>(extraMips.data()), std::streamsize(extraMips.size()));
      if (!out.good()) { out.close(); std::filesystem::remove(tmpPath, ec); return {}; }
    }
    std::filesystem::rename(tmpPath, cachedPath, ec);
    if (ec) {
      // Another thread may have won the race and already written cachedPath.
      std::filesystem::remove(tmpPath, ec);
      if (!std::filesystem::is_regular_file(cachedPath, ec)) return {};
    }
    if (log) {
      log("[MOD-DDS-MIPGEN] file=%s size=%ux%u format=%u mips=%u->%u linear=%d cached=%s",
          srcPath.filename().u8string().c_str(), original.width, original.height, original.format,
          original.mips, fullMips, int(effectiveLinear), cachedPath.filename().u8string().c_str());
    }
    return cachedPath;
  } catch (const std::exception& e) {
    if (log) log("[MOD-DDS-MIPGEN-GAP] file=%s reason=%s", srcPath.filename().u8string().c_str(), e.what());
    return {};
  } catch (...) {
    return {};
  }
}

} // namespace EiemDdsMipBuilder
