ifeq ($(shell uname -s),Darwin)
ifeq ($(origin CXX),default)
CXX := $(shell ls "$$(brew --prefix gcc)"/bin/g++-[0-9]* 2>/dev/null | head -1)
endif
ifeq ($(strip $(CXX)),)
$(error Install Homebrew gcc or set CXX to its versioned g++ executable)
endif
export OMPI_CXX := $(CXX)
export SDKROOT := $(shell xcrun --sdk macosx --show-sdk-path)
endif
