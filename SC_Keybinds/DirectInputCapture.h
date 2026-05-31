#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <wrl/client.h>

// DirectInput device capture for joysticks, gamepads, HOTAS, etc.
class DirectInputCapture {
public:
	struct InputEvent {
		std::string deviceName;     // e.g., "Logitech Extreme 3D"
		std::string inputId;        // e.g., "js1_button1", "js1_x", "gp1_a"
		int deviceIndex = 0;        // 0-based device index (js1 = 0, js2 = 1, etc.)
		bool isButton = false;
		bool isAxis = false;
		int buttonNumber = -1;      // Button index (0-based)
		int axisNumber = -1;        // Axis index (0-based)
		std::string axisName;       // "x", "y", "z", "rotx", "roty", "rotz", "slider1", etc.
		int axisValue = 0;          // Current axis value (-1000 to 1000 normalized)
		bool pressed = false;       // For buttons
	};

	using InputCallback = std::function<void(const InputEvent&)>;

	DirectInputCapture();
	~DirectInputCapture();

	// Initialize DirectInput
	bool Initialize(HWND hwnd, std::string* error = nullptr);
	void Shutdown();

	// Enumerate and acquire devices
	bool EnumerateDevices(std::string* error = nullptr);
	int GetDeviceCount() const { return static_cast<int>(devices_.size()); }
	std::vector<std::string> GetDeviceNames() const;

	// Start/stop polling
	void StartCapture(InputCallback callback);
	void StopCapture();
	bool IsCapturing() const { return isCapturing_; }

	// Poll all devices (call this regularly, e.g., in a timer)
	void Poll();

private:
	struct Device {
		Microsoft::WRL::ComPtr<IDirectInputDevice8> device;
		std::string name;
		GUID guid;
		int index = 0;
		bool isGamepad = false;
		DIJOYSTATE2 previousState = {};
	};

	static BOOL CALLBACK EnumDevicesCallback(const DIDEVICEINSTANCE* instance, VOID* context);
	void ProcessDeviceState(Device& device);
	std::string GenerateInputId(const Device& device, bool isButton, int buttonOrAxisIndex, const std::string& axisName = "") const;

	Microsoft::WRL::ComPtr<IDirectInput8> directInput_;
	std::vector<Device> devices_;
	HWND hwnd_ = nullptr;
	bool isCapturing_ = false;
	InputCallback callback_;
};
