# SoC - CBAP Dynamic Data Provisioning

This application enables provisioning the device with data, required by the Certificate Based Authentication and Pairing (CBAP) application. This is a RAM application, therefore it leaves the original firmware untouched.

## Create Certificate Authority (CA) chain

1. Install the required python packages:

        pip install -r script/requirements.txt
2. Obtain a root Certificate Authority. You can either use your own, or you can create it using this tool:

        python certificate_manager.py --level 0
  * This creates a root CA with the default configuration under this directory:

        ~/.silabs/certificates/ca0_root
  * Continue by creating intermediate CAs. To create a factory CA (level 1) and batch CA (level 2):

        python certificate_manager.py --level 1
        python certificate_manager.py --level 2
  * Similarly, the created CAs can be found under these directories:

        ~/.silabs/certificates/ca1_factory
        ~/.silabs/certificates/ca2_batch

![Certificate Authority chain](image/readme_img0.png)

  * This completes the chain. Each CA has signed the next one. The batch CA can be used for signing the device certificate. About the possible CA configurations please check the help message:

        python certificate_manager.py --help

## Provision

1. Build the project. Only flash for xG22 devices, otherwise it is not needed.

> Note: Make sure there is no other serial/RTT connection opened between your device and your host machine during the provisioning process!
2. Run the provisioning script:

        python provision.py --ca_config <path-to-config-yaml>
  * To use the CA chain we created above:

        python provision.py --ca_config script/ca_configs/ca_chain_full_config.yaml
  * If you wish to create a one-way (asymmetrical) authentication setup - instead of the mutual (symmetrical) authentication - you can also use these prepared configurations. For the verifier role:

        python provision.py --ca_config script/ca_configs/ca_chain_verifier_config.yaml
  * And for the prover role:

        python provision.py --ca_config script/ca_configs/ca_chain_prover_config.yaml
  * For testing purposes, you can use the bundled demo CA chain and just upload the whole chain (full). In this case, just omit this argument:

        python provision.py

> Note: This bundled Certificate Authority chain is for demonstration purposes only, and it is not meant to be used in production.

  * To see how you can configure the device certificate and the RTT connection, please check the help message:

        python provision.py --help

This provisioning script
- establishes RTT connection to the device.
- uploads and runs the DDP RAM application.
- and finally, runs the DDP commands in order to:
  - Generate a device key pair.
  - Generate static authentication data.
  - Generate a common name, based on the device's UUID.
  - Build the device certificate and sign it with the issuer.
  - Inject the certificate into the device.
  - Inject the CA chain certificates into the device as well.

## Devices with small memory

The xG22 chip family does not have the necessary RAM size to run this application as intended. For these devices, this application behaves like a regular Flash-based application. Therefore, the provisioning process is the same, except for
- you need to flash (program) the device with this application before running the provisioning script.
- the provisioning will happen through serial (VCOM) communication instead of RTT.

Please refer to the help message of the provisioning script to see how the serial connection can be configured.

> Note: In this case, the Flash will be overwritten with the provisioning application, therefore the target firmware (CBAP) needs to be re-programmed.

## Resources

[Certificate Based Authentication and Pairing (CBAP)](https://www.silabs.com/wireless/bluetooth/cbap)

[AN1396: Certificate-Based Bluetooth Authentication and Pairing](https://www.silabs.com/documents/public/application-notes/an1396-bluetooth-certificates.pdf)

[Authenticating Silicon Labs Devices Using Device Certificates](https://docs.silabs.com/iot-security/latest/authenticating-devices-using-device-certificates/)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
