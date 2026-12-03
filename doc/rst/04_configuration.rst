.. _lib_camera_configuration:

Configuration
=============

This section provides guidance on configuring the xcore.ai camera library for a variety of hardware platforms and use cases. It covers the main configuration structures, logging options, default settings, and steps required to adapt the library for different boards and sensors.

.. contents::
   :local:
   :class: this-will-duplicate-information-and-it-is-still-useful-here

Logging Options
---------------

The library provides a logging mechanism to help developers debug and monitor the camera's operation. The logging options are available via CMake options. The following options are available:

- -DDEBUG_PRINT_ENABLE_CAM_ISP=1 : This option enables debug prints for the ISP thread. It can be used to monitor the status of the ISP and its components. Disabled by default.
- -DDEBUG_PRINT_ENABLE_CAM_MIPI=1 : This option enables debug prints for the MIPI thread. It can be used to monitor the status of the MIPI receiver and its components. Disabled by default.
- -DDEBUG_PRINT_ENABLE_CAM_I2C=1 : This option enables debug prints for the I2C communication. It can be used to monitor the I2C transactions between the camera sensor and the ISP. Disabled by default.
- -DLIBXCORE_XASSERT_IS_ASSERT=1 : This option configures the library to use the standard ``assert`` C standard library instead of ``lib_xcore/xassert`` for runtime exceptions. Enabling this provides more detailed error reporting, as ``assert`` outputs information about the error location, while ``xassert`` does not. Default is set to 0.

Default Settings
----------------

The library build-time settings are defined in ``camera_conf_default.h``. Each setting is guarded with ``#ifndef``, so any of them can be overridden by the application. The following settings and their default values are available:

.. literalinclude:: ../../lib_camera/api/camera_conf_default.h
   :language: c
   :start-at:  // High-Level Sensor Configuration
   :end-before: /// @}

- ``SENSOR_WIDTH`` / ``SENSOR_HEIGHT``: size of the sensor region the ISP works on. Any requested image region must fit within it. With binning enabled the region is read from twice its size on the sensor, so for the IMX219 it is limited to 1640x1232 (``BINNING_ON``) or 3280x2464 (``BINNING_OFF``).
- ``CONFIG_FLIP``: sensor readout orientation. ``FLIP_VERTICAL`` flips the image vertically in the sensor hardware; the ISP shifts the region of interest by one line to keep the same Bayer pattern.
- ``CONFIG_BINNING``: enables 2x2 binning in the sensor (``BINNING_ON``) or full resolution readout (``BINNING_OFF``).
- ``CONFIG_CENTRALISE``: centres the sensor region within the sensor active area (``CENTRALISE_ON``) or places it at the origin (``CENTRALISE_OFF``).
- ``CONFIG_APPLY_AWB``: ``0`` disables automatic white balance, ``1`` enables it. Only applied to RGB modes.
- ``CONFIG_APPLY_AE``: ``0`` disables automatic exposure, ``1`` applies it once, ``2`` applies it continuously. Only applied to RGB and YUV modes.
- ``CONFIG_STREAMING``: ``0`` starts the sensor for each capture and stops it at the end of the frame (default). ``1`` keeps the sensor streaming, see :ref:`lib_camera_streaming`.
- ``CONFIG_STREAMING_FPS``: target frame rate in streaming mode. It sets the sensor frame period and limits the exposure time to fit in it.

Overriding Default Settings
^^^^^^^^^^^^^^^^^^^^^^^^^^^

There are two ways of overriding the default settings from the application:

**Optional configuration header**: the library declares ``camera_conf.h`` as an optional header (``LIB_OPTIONAL_HEADERS`` in ``lib_build_info.cmake``). If the application provides a file named ``camera_conf.h`` in one of its include directories (``APP_INCLUDES``), XCommon CMake detects it and the library includes it before applying the defaults. Only the settings that need to change have to be defined. For example:

.. code-block:: c

    // camera_conf.h (application)
    #pragma once

    #define CONFIG_FLIP      FLIP_VERTICAL
    #define CONFIG_APPLY_AE  (2)

**Compiler definitions**: settings can also be passed as definitions in the application ``APP_COMPILER_FLAGS``, for example ``-DCONFIG_APPLY_AE=2``.

.. note::

   Do not define the same setting with both methods, as this results in a macro redefinition error. Because ``camera_conf.h`` is also included from XC files (``mapfile.xc``), it must only contain preprocessor definitions.

The ``test_flip_vertical`` hardware test (``tests/hw/test_flip_vertical``) shows an application overriding ``CONFIG_FLIP`` through ``camera_conf.h``.

.. _lib_camera_streaming:

Streaming Mode
--------------

By default (``CONFIG_STREAMING = 0``) the sensor is started when a capture is requested and stopped at the end of the frame. The sensor only collects light while streaming, so every capture waits for the sensor wake-up and the full exposure before the frame is read out, roughly 110 ms with the default exposure.

With ``CONFIG_STREAMING = 1`` the sensor is never stopped between captures. Because the IMX219 has a rolling shutter, the next frame is exposed while the current one is read out, so the exposure no longer adds to the capture time. In this mode the library also:

- doubles the sensor pixel clock (``VTPXCK_DIV`` = 5), halving the readout time (800 lines in 24 ms),
- sets the frame period from ``CONFIG_STREAMING_FPS``, never shorter than readout plus a minimum vertical blanking,
- limits the exposure so it fits in the frame period; any extra gain requested by the auto exposure is applied as analog (then digital) gain.

A capture request (:c:func:`camera_isp_start_capture`) is served by the next complete frame. Requesting the next frame right after :c:func:`camera_isp_get_capture` returns gives one frame per sensor frame: 30 fps was measured in ``RGB1``, ``RGB2``, ``RGB4`` and ``YUV2`` modes with the default ``CONFIG_STREAMING_FPS = 30``. The exposure limit at 30 fps (about 33 ms) is above the largest exposure of the default exposure table, so the auto exposure behaves as in start/stop mode.

.. code-block:: c

    // camera_conf.h (application)
    #pragma once

    #define CONFIG_STREAMING      (1)
    #define CONFIG_STREAMING_FPS  (30)

Things to take into account:

- The sensor keeps streaming until :c:func:`camera_isp_stop` is called, which stops it between frames. Stop the sensor before other long operations that load the system (for example writing files to the host over xSCOPE) and before the application exits. The next capture request starts the sensor again.
- The ISP thread only delivers complete frames. While the auto exposure is adjusting, its computation at the end of a frame can take longer than the vertical blanking; the next frame is then incomplete, it is dropped and the capture is served by the following frame. This only happens while the exposure is being adjusted (or periodically with ``CONFIG_APPLY_AE = 2``).
- Use two image buffers alternately if the application processes a frame while the next one is being captured.

The diagram below shows a streaming session: the sensor runs continuously, each capture request is served by the next complete frame, rows are forwarded through the line callback as they are produced, and :c:func:`camera_isp_stop` stops the sensor at the next end of frame.

.. uml:: ../images/diagram-isp-streaming.uml
    :alt: Streaming Sequence Diagram
    :caption: Streaming Sequence Diagram
    :align: center
    :width: 100%

Line Callback
^^^^^^^^^^^^^

Rows of the output image can be forwarded as soon as they are produced, without waiting for the end of the frame, for example to a USB Video Class (UVC) interface. The library calls :c:func:`camera_isp_line_callback` from the ISP thread every time an output row is complete. The default implementation is empty (weak symbol); the application overrides it by defining a function with the same signature:

.. code-block:: c

    void camera_isp_line_callback(const image_cfg_t* image, unsigned row, const int8_t* row_data) {
        // row_data: image->width * image->channels bytes, in the capture mode format
        // (YUV422 in MODE_YUV2), already white balanced for RGB modes.
        // Keep it short: copy or forward the data and return.
    }

Rows arrive in order from ``0`` to ``image->height - 1``. If a frame is dropped (see above), rows start again from ``0``. The callback runs inside the ISP thread, so the time spent in it adds to the ISP processing per sensor line (one sensor line every 29.9 us in streaming mode); it must return quickly.

The ``test_streaming`` hardware test (``tests/hw/test_streaming``) shows streaming mode with a line callback.

Image Configuration
-------------------

The primary structure used to configure these options is through `camera_cfg_t` for camera-specific settings and `image_cfg_t` for image-related settings. For more details on these structures, please refer to the API section :ref:`lib_camera_api_reference`.

Below is an example configuration:

.. code-block:: c

    camera_cfg_t config = {
        .offset_x = 0.2,
        .offset_y = 0.3,
        .mode = MODE_RGB2,
    };

    image_cfg_t image = {
        .height = 192,
        .width = 240,
        .channels = 3,
        .size = h * w * ch,
        .ptr = &image_buffer[0],
        .config = &config
    };

In this example, the user has set the image size to 192x240 pixels with 3 channels (RGB). The `ptr` field points to the buffer where the image data will be stored. The `config` field points to the camera configuration structure, which contains additional settings such as offsets and modes. In this case ``MODE_RGB2`` is selected, meaning that the image will take a region of 384x480 pixels from the sensor area to produce a 192x240 image. The offsets are set to 0.2 and 0.3, which means that the image will start from 20% and 30% of the sensor's maximum area.


Adding Support for the xcore.ai Evaluation Kit
----------------------------------------------

The |explorer board| (|explorer board ref|) is a development board that can be used with the xcore.ai camera library, it has a compatible FPC-24 connector and a MIPI D-PHY receiver. It can support cameras like the Raspberry Pi camera module v2.1 (IMX219) directly. The main difference is the board layout, in the |explorer board|, I2C and MIPI lines collide in the same tile, so the user will need to adapt the hardware or software to make it work.

Regarding the **Hardware solution**, the user can route free pins on tile[1] to the I2C signals from tile [0] (SCL:X0D37:D16, SDA:X0D38:D17). This allows reuse of the same code as used for the |vision board|. MIPI can be placed in both tiles, with the only restriction that MIPI and USB can't be placed on the same tile. The specific ports and pin assignments for the board can be found in the corresponding XN file and the board's manual. :numref:`expl-board-conn` illustrates how to achieve this:

.. _expl-board-conn:
.. figure:: ../images/expl-board-conn.png
  :align: center
  :alt: I2C connections
  :width: 60%

  |explorer board| I2C connections

In this configuration, free pins on tile[1] (X1D56, X1D57) are used to connect the I2C signals from tile[0] (SDA, SCL respectively). 

Regarding the **Software solution**, the user will need to adapt the code to work with the |explorer board|. The following sections provide a guide on how to do this. The first change is to adapt the entry point of the program as follows:

.. tab:: |vision board|

    .. code-block:: c

        #define  SCL_BIT_POS  0x1
        #define  SCL_BIT_MASK 0xC
        #define  SDA_BIT_POS  0x0
        #define  SDA_BIT_MASK 0xC


        on tile[1]: camera_main(c_cam);
        on tile[1]: user_app(c_cam);


.. tab:: |explorer board|

    .. code-block:: c

        #define CAMERA_MIPI_TILE 1
        #define CAMERA_I2C_TILE  0

        #define  SCL_BIT_POS  0x0
        #define  SCL_BIT_MASK 0x0
        #define  SDA_BIT_POS  0x0
        #define  SDA_BIT_MASK 0x0

        on tile[CAMERA_MIPI_TILE]: camera_main(c_cam, c_i2c);
        on tile[CAMERA_MIPI_TILE]: user_app(c_cam);
        on tile[CAMERA_I2C_TILE]: camera_sensor_control_rx(c_i2c);

The main difference is that in the |vision board| the I2C and MIPI are on the same tile, so the sensor control object can be called directly as a function, while in the |explorer board|, the I2C and MIPI ports are on different tiles, therefore the user will need to create a new thread (in the example ``camera_sensor_control_rx``) to handle the I2C control, and both threads will communicate via a channel (in the example, ``c_i2c``).

To enable this, the ``camera_main`` function needs to accept a second channel parameter, ``c_i2c``. This channel is used for communication between the ISP thread and the I2C control thread, and should be passed to ``camera_isp_thread``.

.. code-block:: c

   void camera_main(chanend_t c_cam, chanend_t c_i2c) {
    /*
    .....
    */
    PAR_JOBS(
        PJOB(camera_mipi_rx, (ctx.p_mipi_rxd, ctx.p_mipi_rxa, c_pkt.end_a, c_ctrl.end_a)),
        PJOB(camera_isp_thread,(c_pkt.end_b, c_ctrl.end_b, c_cam, c_i2c))
    );

The key distinction is that, on the |explorer board|, I2C commands are not issued directly from the ISP thread. Instead, the ISP thread invokes ``camera_sensor_control_tx``, which transmits the command over a channel to a dedicated thread (``camera_sensor_control_rx``) running on the tile with I2C access. This thread receives the command and performs the actual I2C transaction with the camera sensor. This separation enables inter-tile communication and proper handling of hardware constraints.

.. tab:: |vision board|

  .. code-block:: c

    camera_sensor_init();

.. tab:: |explorer board|

  .. code-block:: c

    camera_sensor_control_tx(SENSOR_INIT, 0);

The ``camera_sensor_control_rx`` thread is responsible for receiving I2C control commands over the ``c_i2c`` channel (sent via ``camera_sensor_control_tx``) and executing them on the sensor.

Below is a definition of what the ``camera_sensor_control_rx`` thread could look like:

.. code-block:: c

   void camera_sensor_control_rx(chanend_t c_i2c){
     uint32_t encoded_response;
     sensor_control_t cmd;
     uint8_t arg;
     int ret = 0;

     SELECT_RES(
       CASE_THEN(c_i2c, c_i2c_handler))
     {
       c_i2c_handler: {
         encoded_response = chan_in_word(c_i2c);
         cmd = (sensor_control_t)DECODE_CMD(encoded_response);
         arg = DECODE_ARG(encoded_response);
         switch (cmd)
         {
         case SENSOR_INIT:
           camera_sensor_init(); break;
         // ...
         }
         assert((ret == 0) && "Could not perform I2C write");
       }
     }
   }

   void camera_sensor_control_tx(chanend_t c_i2c, sensor_control_t cmd, uint8_t arg) {
     uint32_t encoded_command = ENCODE_CTRL(cmd, arg);
     chan_out_word(c_i2c, encoded_command);
   }

After implementing the above changes, the user will need to rebuild the application. The user can then run the example and verify that the camera is working correctly.


Adding Support for Other Boards
-------------------------------

The xcore.ai camera library is designed to work with the supported hardware listed in the :ref:`lib_camera_supported_hardware` section. However, it can be adapted to work with other boards that meet the minimum hardware requirements.

If the board meets these requirements, it may be necessary to adapt either the hardware or software configuration, depending on the board's architecture.

If both MIPI and I2C interfaces are available on the same tile, the code for the |vision board| can generally be reused. Update the XN file and adjust the I2C port initialisation as needed, typically found under the ``sensor`` folder.

If MIPI and I2C are located on separate tiles, follow the approach described in the previous section for the |explorer board|. This involves creating a dedicated thread for I2C control and establishing inter-tile communication via channels.

Additionally, ensure that the MIPI connector meets D-PHY specifications and that I2C lines are correctly routed to the appropriate pins for the custom board. Board-specific configuration may require further adjustments to the hardware description and initialisation code.

Adding a New Sensor
-------------------

This section describes how to add a new sensor to the xcore.ai camera library.
It covers both hardware and software aspects, including the necessary steps to ensure compatibility and functionality.

First, the user will need to see if their sensor is compatible with the |vision board|.

The sensor has to:

- Support MIPI CSI2 protocol
- Be driven from a 3.3V source
- Have a compatible FPC-24 camera connector.

:numref:`vision_board_fpc` shows the pinout of the 24-pin FPC connector on the |vision board|:

.. _vision_board_fpc:
.. figure:: ../images/vision_board_fpc.png
  :align: center
  :alt: FPC-24 connector pinout
  :width: 60%
  
  FPC-24 connector pinout

Once a compatible sensor is available, the user will need to adapt the software. 

By navigating to ``sensors/api/SensorBase.hpp``, the user will find the ``SensorBase`` class which is intended to be derived from.
It doesn't have anything to do with a particular sensor, it only provides an API to do basic I2C communication with the sensor.
Inside ``SensorBase`` class users can also find some public virtual methods which will have to be implemented in the derived class.

In order to implement a new sensor, the user will need to create a directory in ``lib_camera/src/sensors``, implement a derived class with 
``initialize()``, ``stream_start()``, ``stream_stop()``, ``set_exposure()``, ``configure()`` and ``control()`` methods.

After that's been done, the user will need to rebuild the application. 
