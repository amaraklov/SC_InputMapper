#include "DirectInputCapture.h"
#include <iostream>
#include <cmath>

DirectInputCapture::DirectInputCapture() = default;

DirectInputCapture::~DirectInputCapture() {
	Shutdown();
}

bool DirectInputCapture::Initialize(HWND hwnd, std::string* error) {
	if (directInput_) {
		return true; // Already initialized
	}

	hwnd_ = hwnd;

	HRESULT hr = DirectInput8Create(
		GetModuleHandle(nullptr),
		DIRECTINPUT_VERSION,
		IID_IDirectInput8,
		reinterpret_cast<void**>(directInput_.GetAddressOf()),
		nullptr
	);

	if (FAILED(hr)) {
		if (error) {
			*error = "Failed to create DirectInput8 interface. HRESULT: " + std::to_string(hr);
		}
		return false;
	}

	return true;
}

void DirectInputCapture::Shutdown() {
	StopCapture();

	// Unacquire and release all devices
	for (Device& device : devices_) {
		if (device.device) {
			device.device->Unacquire();
			device.device.Reset();
		}
	}
	devices_.clear();

	if (directInput_) {
		directInput_.Reset();
	}
}

BOOL CALLBACK DirectInputCapture::EnumDevicesCallback(const DIDEVICEINSTANCE* instance, VOID* context) {
	auto* capture = static_cast<DirectInputCapture*>(context);

	// Create device
	Microsoft::WRL::ComPtr<IDirectInputDevice8> device;
	HRESULT hr = capture->directInput_->CreateDevice(instance->guidInstance, device.GetAddressOf(), nullptr);
	if (FAILED(hr)) {
		return DIENUM_CONTINUE;
	}

	// Set data format to joystick
	hr = device->SetDataFormat(&c_dfDIJoystick2);
	if (FAILED(hr)) {
		return DIENUM_CONTINUE;
	}

	// Set cooperative level (background, non-exclusive)
	hr = device->SetCooperativeLevel(capture->hwnd_, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE);
	if (FAILED(hr)) {
		return DIENUM_CONTINUE;
	}

	// Set axis ranges
	DIPROPRANGE range;
	range.diph.dwSize = sizeof(DIPROPRANGE);
	range.diph.dwHeaderSize = sizeof(DIPROPHEADER);
	range.diph.dwHow = DIPH_DEVICE;
	range.diph.dwObj = 0;
	range.lMin = -1000;
	range.lMax = 1000;
	device->SetProperty(DIPROP_RANGE, &range.diph);

	// Acquire the device
	device->Acquire();

	// Add to device list
	Device dev;
	dev.device = device;
	// Convert wide string to narrow string
	char narrowName[260];
	WideCharToMultiByte(CP_UTF8, 0, instance->tszInstanceName, -1, narrowName, 260, nullptr, nullptr);
	dev.name = narrowName;
	dev.guid = instance->guidInstance;
	dev.index = static_cast<int>(capture->devices_.size());

	// Check if it's a gamepad based on device type
	dev.isGamepad = GET_DIDEVICE_TYPE(instance->dwDevType) == DI8DEVTYPE_GAMEPAD;

	// Initialize previous state
	ZeroMemory(&dev.previousState, sizeof(DIJOYSTATE2));

	capture->devices_.push_back(dev);

	return DIENUM_CONTINUE;
}

bool DirectInputCapture::EnumerateDevices(std::string* error) {
	if (!directInput_) {
		if (error) {
			*error = "DirectInput not initialized. Call Initialize() first.";
		}
		return false;
	}

	devices_.clear();

	// Enumerate all game controllers
	HRESULT hr = directInput_->EnumDevices(
		DI8DEVCLASS_GAMECTRL,
		EnumDevicesCallback,
		this,
		DIEDFL_ATTACHEDONLY
	);

	if (FAILED(hr)) {
		if (error) {
			*error = "Failed to enumerate DirectInput devices. HRESULT: " + std::to_string(hr);
		}
		return false;
	}

	return true;
}

std::vector<std::string> DirectInputCapture::GetDeviceNames() const {
	std::vector<std::string> names;
	for (const Device& device : devices_) {
		names.push_back(device.name);
	}
	return names;
}

void DirectInputCapture::StartCapture(InputCallback callback) {
	callback_ = callback;
	isCapturing_ = true;
}

void DirectInputCapture::StopCapture() {
	isCapturing_ = false;
	callback_ = nullptr;
}

void DirectInputCapture::Poll() {
	if (!isCapturing_ || !callback_) {
		return;
	}

	for (Device& device : devices_) {
		if (!device.device) {
			continue;
		}

		// Poll the device
		device.device->Poll();

		// Get device state
		DIJOYSTATE2 state;
		HRESULT hr = device.device->GetDeviceState(sizeof(DIJOYSTATE2), &state);

		if (FAILED(hr)) {
			// Try to reacquire
			device.device->Acquire();
			continue;
		}

		// Process state changes
		ProcessDeviceState(device);

		// Store current state as previous
		device.previousState = state;
	}
}

void DirectInputCapture::ProcessDeviceState(Device& device) {
	DIJOYSTATE2 state;
	HRESULT hr = device.device->GetDeviceState(sizeof(DIJOYSTATE2), &state);
	if (FAILED(hr)) {
		return;
	}

	// Check buttons (0-127)
	for (int i = 0; i < 128; ++i) {
		bool pressed = (state.rgbButtons[i] & 0x80) != 0;
		bool wasPressedBefore = (device.previousState.rgbButtons[i] & 0x80) != 0;

		if (pressed && !wasPressedBefore) {
			// Button press detected
			InputEvent event;
			event.deviceName = device.name;
			event.deviceIndex = device.index;
			event.isButton = true;
			event.buttonNumber = i;
			event.pressed = true;
			event.inputId = GenerateInputId(device, true, i);

			callback_(event);
		}
	}

	// Check axes - only report if significant change (to avoid noise)
	const int AXIS_THRESHOLD = 100; // Deadzone

	// X axis
	if (std::abs(state.lX - device.previousState.lX) > AXIS_THRESHOLD) {
		InputEvent event;
		event.deviceName = device.name;
		event.deviceIndex = device.index;
		event.isAxis = true;
		event.axisNumber = 0;
		event.axisName = "x";
		event.axisValue = static_cast<int>(state.lX);
		event.inputId = GenerateInputId(device, false, 0, "x");
		callback_(event);
	}

	// Y axis
	if (std::abs(state.lY - device.previousState.lY) > AXIS_THRESHOLD) {
		InputEvent event;
		event.deviceName = device.name;
		event.deviceIndex = device.index;
		event.isAxis = true;
		event.axisNumber = 1;
		event.axisName = "y";
		event.axisValue = static_cast<int>(state.lY);
		event.inputId = GenerateInputId(device, false, 1, "y");
		callback_(event);
	}

	// Z axis (throttle)
	if (std::abs(state.lZ - device.previousState.lZ) > AXIS_THRESHOLD) {
		InputEvent event;
		event.deviceName = device.name;
		event.deviceIndex = device.index;
		event.isAxis = true;
		event.axisNumber = 2;
		event.axisName = "z";
		event.axisValue = static_cast<int>(state.lZ);
		event.inputId = GenerateInputId(device, false, 2, "z");
		callback_(event);
	}

	// Rotation X
	if (std::abs(state.lRx - device.previousState.lRx) > AXIS_THRESHOLD) {
		InputEvent event;
		event.deviceName = device.name;
		event.deviceIndex = device.index;
		event.isAxis = true;
		event.axisNumber = 3;
		event.axisName = "rotx";
		event.axisValue = static_cast<int>(state.lRx);
		event.inputId = GenerateInputId(device, false, 3, "rotx");
		callback_(event);
	}

	// Rotation Y
	if (std::abs(state.lRy - device.previousState.lRy) > AXIS_THRESHOLD) {
		InputEvent event;
		event.deviceName = device.name;
		event.deviceIndex = device.index;
		event.isAxis = true;
		event.axisNumber = 4;
		event.axisName = "roty";
		event.axisValue = static_cast<int>(state.lRy);
		event.inputId = GenerateInputId(device, false, 4, "roty");
		callback_(event);
	}

	// Rotation Z
	if (std::abs(state.lRz - device.previousState.lRz) > AXIS_THRESHOLD) {
		InputEvent event;
		event.deviceName = device.name;
		event.deviceIndex = device.index;
		event.isAxis = true;
		event.axisNumber = 5;
		event.axisName = "rotz";
		event.axisValue = static_cast<int>(state.lRz);
		event.inputId = GenerateInputId(device, false, 5, "rotz");
		callback_(event);
	}

	// Sliders
	for (int i = 0; i < 2; ++i) {
		if (std::abs(state.rglSlider[i] - device.previousState.rglSlider[i]) > AXIS_THRESHOLD) {
			InputEvent event;
			event.deviceName = device.name;
			event.deviceIndex = device.index;
			event.isAxis = true;
			event.axisNumber = 6 + i;
			event.axisName = "slider" + std::to_string(i + 1);
			event.axisValue = static_cast<int>(state.rglSlider[i]);
			event.inputId = GenerateInputId(device, false, 6 + i, event.axisName);
			callback_(event);
		}
	}

	// POV hats
	for (int i = 0; i < 4; ++i) {
		if (state.rgdwPOV[i] != device.previousState.rgdwPOV[i]) {
			// POV is centered
			if (LOWORD(state.rgdwPOV[i]) == 0xFFFF) {
				continue;
			}

			// POV direction (0 = up, 9000 = right, 18000 = down, 27000 = left)
			int angle = state.rgdwPOV[i] / 100;
			std::string direction;
			if (angle >= 315 || angle < 45) direction = "up";
			else if (angle >= 45 && angle < 135) direction = "right";
			else if (angle >= 135 && angle < 225) direction = "down";
			else if (angle >= 225 && angle < 315) direction = "left";

			InputEvent event;
			event.deviceName = device.name;
			event.deviceIndex = device.index;
			event.isButton = true; // Treat POV as button-like
			event.buttonNumber = 128 + (i * 4); // Offset from regular buttons
			event.pressed = true;
			event.inputId = GenerateInputId(device, false, 0, "pov" + std::to_string(i + 1) + "_" + direction);
			callback_(event);
		}
	}
}

std::string DirectInputCapture::GenerateInputId(const Device& device, bool isButton, int buttonOrAxisIndex, const std::string& axisName) const {
	std::string prefix = device.isGamepad ? "gp" : "js";
	int deviceNum = device.index + 1; // 1-based for Star Citizen

	if (isButton) {
		return prefix + std::to_string(deviceNum) + "_button" + std::to_string(buttonOrAxisIndex + 1);
	} else {
		if (!axisName.empty()) {
			return prefix + std::to_string(deviceNum) + "_" + axisName;
		}
		return prefix + std::to_string(deviceNum) + "_axis" + std::to_string(buttonOrAxisIndex);
	}
}
