#include "dx12_backend.h"
#include "../../core/log.h"
#include "../../editor/editor_ui.h"
#include <imgui.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx12.h>
#include <cstring>
#include <string>
#include <glm/gtc/type_ptr.hpp>
const char *shaderSource = R"(
cbuffer SceneConstants : register(b0) {
    float4x4 mvp;
    float4x4 model;
    float4   lightDir;
    float4   lightColor;
    float4   ambient;
    int      isSkybox;
    float3   pad;
};

struct VSInput {
    float3 position : POSITION;
    float3 normal   : NORMAL;
    float3 color    : COLOR;
};

struct PSInput {
    float4 position : SV_POSITION;
    float3 normal   : NORMAL;
    float3 color    : COLOR;
    float3 worldPos : TEXCOORD0;
};

PSInput VSMain(VSInput input) {
    PSInput output;
    output.position = mul(float4(input.position, 1.0f), mvp);
    output.normal   = mul(float4(input.normal, 0.0f), model).xyz;
    output.color    = input.color;
    output.worldPos = mul(float4(input.position, 1.0f), model).xyz;
    return output;
}

float4 PSMain(PSInput input) : SV_TARGET {
    if (isSkybox) {
        return float4(input.color, 1.0f);
    }

    // Diffuse lighting
    float3 norm    = normalize(input.normal);
    float3 light   = normalize(-lightDir.xyz);
    float  diff    = max(dot(norm, light), 0.0f);
    float3 diffuse = diff * lightColor.xyz;
    float3 ambCol  = ambient.xyz;

    float3 finalColor = (ambCol + diffuse) * input.color;
    return float4(finalColor, 1.0f);
}
)";
bool EngineImpl::UploadBuffer(const void *data, UINT size,
                          ID3D12Resource **buffer)
{
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = size;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    HRESULT hr = device->CreateCommittedResource(
        &hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr, IID_PPV_ARGS(buffer));
    if (FAILED(hr))
        return false;
    void *mapped = nullptr;
    (*buffer)->Map(0, nullptr, &mapped);
    memcpy(mapped, data, size);
    (*buffer)->Unmap(0, nullptr);
    return true;
}
void EngineImpl::InitDepthBuffer()
{
    D3D12_RESOURCE_DESC dd = {};
    dd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    dd.Width = WIDTH;
    dd.Height = HEIGHT;
    dd.DepthOrArraySize = 1;
    dd.MipLevels = 1;
    dd.Format = DXGI_FORMAT_D32_FLOAT;
    dd.SampleDesc.Count = 1;
    dd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_CLEAR_VALUE cv = {};
    cv.Format = DXGI_FORMAT_D32_FLOAT;
    cv.DepthStencil.Depth = 1.0f;
    cv.DepthStencil.Stencil = 0;

    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;

    device->CreateCommittedResource(
        &hp, D3D12_HEAP_FLAG_NONE, &dd,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        &cv, IID_PPV_ARGS(&depthBuffer));

    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;

    device->CreateDepthStencilView(depthBuffer, &dsvDesc,
                                   dsvHeap->GetCPUDescriptorHandleForHeapStart());

    Logger::Info("[DX12] Depth buffer ready");
}
void EngineImpl::InitShaders()
{
    // Root signature — one CBV
    D3D12_ROOT_PARAMETER rp = {};
    rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rp.Descriptor.ShaderRegister = 0;
    rp.Descriptor.RegisterSpace = 0;
    rp.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC rsd = {};
    rsd.NumParameters = 1;
    rsd.pParameters = &rp;
    rsd.Flags =
        D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ID3DBlob *rsBlob = nullptr, *rsErr = nullptr;
    D3D12SerializeRootSignature(&rsd,
                                D3D_ROOT_SIGNATURE_VERSION_1, &rsBlob, &rsErr);
    device->CreateRootSignature(0,
                                rsBlob->GetBufferPointer(),
                                rsBlob->GetBufferSize(),
                                IID_PPV_ARGS(&rootSignature));

    // Compile shaders
    ID3DBlob *vs = nullptr, *ps = nullptr, *err = nullptr;
    D3DCompile(shaderSource, strlen(shaderSource),
               nullptr, nullptr, nullptr,
               "VSMain", "vs_5_0", 0, 0, &vs, &err);
    if (err)
    {
        Logger::Error(std::string("[Shader Error] ") +
                      static_cast<const char *>(err->GetBufferPointer()));
        err->Release();
    }
    D3DCompile(shaderSource, strlen(shaderSource),
               nullptr, nullptr, nullptr,
               "PSMain", "ps_5_0", 0, 0, &ps, &err);

    D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,
         0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT,
         0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT,
         0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };

    // Depth stencil state
    D3D12_DEPTH_STENCIL_DESC dsd = {};
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D12_COMPARISON_FUNC_LESS;

    // Scene PSO (with depth)
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = {};
    pd.pRootSignature = rootSignature;
    pd.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
    pd.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
    pd.InputLayout = {layout, 3};
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pd.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    pd.NumRenderTargets = 1;
    pd.SampleDesc.Count = 1;
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
    pd.RasterizerState.DepthClipEnable = TRUE;
    pd.BlendState.RenderTarget[0].RenderTargetWriteMask =
        D3D12_COLOR_WRITE_ENABLE_ALL;
    pd.DepthStencilState = dsd;
    device->CreateGraphicsPipelineState(&pd,
                                        IID_PPV_ARGS(&pipelineState));

    // Skybox PSO (depth test but no depth write)
    dsd.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    dsd.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    pd.DepthStencilState = dsd;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_FRONT;
    device->CreateGraphicsPipelineState(&pd,
                                        IID_PPV_ARGS(&skyboxPSO));

    Logger::Info("[DX12] Shaders ready");
}
void EngineImpl::InitConstantBuffer()
{
    UINT size = (sizeof(SceneConstants) + 255) & ~255;
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = size;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE,
                                    &rd, D3D12_RESOURCE_STATE_GENERIC_READ,
                                    nullptr, IID_PPV_ARGS(&constantBuffer));
    constantBuffer->Map(0, nullptr, (void **)&cbData);
}
void EngineImpl::WaitForGPU()
{
    commandQueue->Signal(fence, ++fenceValue);
    if (fence->GetCompletedValue() < fenceValue)
    {
        fence->SetEventOnCompletion(fenceValue, fenceEvent);
        WaitForSingleObject(fenceEvent, INFINITE);
    }
}
void EngineImpl::Render()
{
    float bx = physics.GetBoxX();
    float by = physics.GetBoxY();
    float bz = physics.GetBoxZ();

    glm::mat4 view = glm::lookAt(
        cameraPos, cameraPos + cameraFront, cameraUp);
    glm::mat4 proj = glm::perspective(
        glm::radians(60.0f),
        (float)WIDTH / HEIGHT, 0.1f, 2000.0f);

    // --- Begin recording ---
    commandAllocator->Reset();
    commandList->Reset(commandAllocator, pipelineState);

    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = renderTargets[frameIndex];
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    commandList->ResourceBarrier(1, &barrier);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv =
        rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += frameIndex * rtvDescSize;
    D3D12_CPU_DESCRIPTOR_HANDLE dsv =
        dsvHeap->GetCPUDescriptorHandleForHeapStart();

    commandList->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
    const float clear[] = {0.45f, 0.65f, 0.95f, 1.0f};
    commandList->ClearRenderTargetView(rtv, clear, 0, nullptr);
    commandList->ClearDepthStencilView(dsv,
                                       D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    D3D12_VIEWPORT vp = {0, 0, (float)WIDTH, (float)HEIGHT, 0, 1};
    D3D12_RECT sc = {0, 0, WIDTH, HEIGHT};
    commandList->RSSetViewports(1, &vp);
    commandList->RSSetScissorRects(1, &sc);
    commandList->SetGraphicsRootSignature(rootSignature);
    commandList->IASetPrimitiveTopology(
        D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    SceneConstants cb = {};

    // Light direction (sun from upper right)
    cb.lightDir[0] = -0.5f;
    cb.lightDir[1] = -1.0f;
    cb.lightDir[2] = 0.3f;
    cb.lightDir[3] = 0.0f;
    cb.lightColor[0] = 1.0f;
    cb.lightColor[1] = 0.95f;
    cb.lightColor[2] = 0.8f;
    cb.lightColor[3] = 1.0f;
    cb.ambient[0] = 0.2f;
    cb.ambient[1] = 0.2f;
    cb.ambient[2] = 0.25f;
    cb.ambient[3] = 1.0f;

    // ---- DRAW SKYBOX ----
    commandList->SetPipelineState(skyboxPSO);
    cb.isSkybox = 1;

    // Skybox moves with camera so it never feels far away
    glm::mat4 skyModel = glm::translate(
        glm::mat4(1.0f), cameraPos);
    glm::mat4 skyMVP = glm::transpose(proj * view * skyModel);
    memcpy(cb.mvp, glm::value_ptr(skyMVP), 64);
    memcpy(cb.model, glm::value_ptr(skyModel), 64);
    memcpy(cbData, &cb, sizeof(cb));

    commandList->SetGraphicsRootConstantBufferView(
        0, constantBuffer->GetGPUVirtualAddress());
    commandList->IASetVertexBuffers(0, 1, &skyVBView);
    commandList->IASetIndexBuffer(&skyIBView);
    commandList->DrawIndexedInstanced(36, 1, 0, 0, 0);

    // ---- DRAW SCENE MESH OBJECTS ----
    // The editor Scene is now the source of truth for visible mesh transforms.
    commandList->SetPipelineState(pipelineState);
    cb.isSkybox = 0;
    cb.ambient[0] = 0.2f;
    cb.ambient[1] = 0.2f;
    cb.ambient[2] = 0.25f;

    commandList->IASetVertexBuffers(0, 1, &cubeVBView);
    commandList->IASetIndexBuffer(&cubeIBView);
    commandList->SetGraphicsRootConstantBufferView(
        0, constantBuffer->GetGPUVirtualAddress());

    for (const GameObject &object : scene.GetObjects())
    {
        if (!object.active || object.type != SceneObjectType::Mesh)
            continue;

        glm::vec3 position = object.transform.position;
        // Keep the existing physics demo connected to the Cube while playing.
        if (editorPlaying && object.name == "Cube")
            position = glm::vec3(bx, by, bz);

        glm::mat4 model(1.0f);
        model = glm::translate(model, position);
        model = glm::rotate(model, glm::radians(object.transform.rotation.x),
                            glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::rotate(model, glm::radians(object.transform.rotation.y),
                            glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::rotate(model, glm::radians(object.transform.rotation.z),
                            glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, object.transform.scale);

        glm::mat4 mvp = glm::transpose(proj * view * model);
        glm::mat4 shaderModel = glm::transpose(model);
        memcpy(cb.mvp, glm::value_ptr(mvp), 64);
        memcpy(cb.model, glm::value_ptr(shaderModel), 64);

        // Ground keeps a green ambient tint; regular meshes use neutral lighting.
        if (object.name == "Ground")
        {
            cb.ambient[0] = 0.15f;
            cb.ambient[1] = 0.3f;
            cb.ambient[2] = 0.1f;
        }
        else
        {
            cb.ambient[0] = 0.2f;
            cb.ambient[1] = 0.2f;
            cb.ambient[2] = 0.25f;
        }
        memcpy(cbData, &cb, sizeof(cb));
        commandList->DrawIndexedInstanced(36, 1, 0, 0, 0);
    }


    // ---- DEAR IMGUI OVERLAY ----
    if (imguiSrvHeap)
    {
        ImGui_ImplDX12_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        if (paused)
        {
            ImDrawList *background = ImGui::GetBackgroundDrawList();
            background->AddRectFilled(
                ImVec2(0.0f, 0.0f), ImVec2((float)WIDTH, (float)HEIGHT),
                IM_COL32(5, 6, 12, 175));

            const ImVec2 panelSize(440.0f, showSettings ? 430.0f : 390.0f);
            ImGui::SetNextWindowPos(
                ImVec2(WIDTH * 0.5f, HEIGHT * 0.5f),
                ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(panelSize, ImGuiCond_Always);
            ImGui::Begin("##SoulSpiderPause", nullptr,
                         ImGuiWindowFlags_NoDecoration |
                         ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoSavedSettings);

            ImGui::Dummy(ImVec2(0.0f, 5.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.78f, 0.65f, 1.0f, 1.0f));
            ImGui::SetWindowFontScale(1.45f);
            ImGui::TextUnformatted("SOULSPIDER CORE");
            ImGui::SetWindowFontScale(1.0f);
            ImGui::PopStyleColor();
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (showSettings)
            {
                ImGui::TextUnformatted("SETTINGS");
                ImGui::Spacing();
                ImGui::TextUnformatted("Mouse sensitivity");
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::SliderFloat("##MouseSensitivity", &mouseSensitivity, 0.01f, 0.30f, "%.2f");
                ImGui::Spacing();
                if (ImGui::Button("BACK", ImVec2(-1.0f, 42.0f)))
                    showSettings = false;
            }
            else
            {
                ImGui::TextDisabled("GAME PAUSED");
                ImGui::Spacing();
                if (ImGui::Button("RESUME", ImVec2(-1.0f, 48.0f)))
                    TogglePause();
                if (ImGui::Button("SETTINGS", ImVec2(-1.0f, 48.0f)))
                    showSettings = true;
                if (ImGui::Button("MAIN MENU", ImVec2(-1.0f, 48.0f)))
                    showMainMenuNotice = true;
                if (showMainMenuNotice)
                {
                    ImGui::Spacing();
                    ImGui::TextWrapped("Main Menu screen is planned for a later engine milestone.");
                }
                ImGui::Spacing();
                if (ImGui::Button("QUIT GAME", ImVec2(-1.0f, 48.0f)))
                    PostMessage(hwnd, WM_CLOSE, 0, 0);
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::TextDisabled("ESC  -  Resume / Pause");
            ImGui::End();
        }

        if (!paused)
        {
            DrawEditorUI(scene, editorPlaying, dpiScale,
                         static_cast<float>(WIDTH), static_cast<float>(HEIGHT));
            SetCursorCaptured(editorPlaying);
        }

        ImGui::Render();
        ID3D12DescriptorHeap *heaps[] = {imguiSrvHeap};
        commandList->SetDescriptorHeaps(1, heaps);
        ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);
    }

    // ---- PRESENT ----
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    commandList->ResourceBarrier(1, &barrier);
    commandList->Close();

    ID3D12CommandList *lists[] = {commandList};
    commandQueue->ExecuteCommandLists(1, lists);
    swapChain->Present(1, 0);
    WaitForGPU();
    frameIndex = swapChain->GetCurrentBackBufferIndex();
}
