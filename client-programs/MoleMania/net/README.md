The v4 minimal client and UART framing are vendored from the local UzeNet
custom-firmware client/include/src tree, October 2026. GPL-3.0; see COPYING.
The USART bootstrap follows Amoebax's nonblocking, provisioned-module adapter.
Only one un_minimal implementation is linked: AVR assembly on hardware, C in
host tests. The game never installs firmware or provisions credentials.
