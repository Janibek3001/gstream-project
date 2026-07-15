# Gstream project 


### Data pipeline graph:
```
GstPipeline ("stream-pipeline")
===============================

RTSP BRANCH                          WEBCAM BRANCH
------------                         -------------
+----------------+                   +--------------------+
|  rtspsrc       |                   |  v4l2src           |
|  ("src")       |                   |  ("webcam-source") |
+----------------+                   +--------------------+
        : (dynamic pad-added)                 |
        v                                     v
+----------------+                   +--------------------+
| rtph264depay   |                   |  videoconvert       |
| ("rtsp-depay") |                   |  ("webcam-convert") |
+----------------+                   +--------------------+
        |                                     |
        v                                     v
+----------------+                   +--------------------+
| h264parse      |                   |  videoscale         |
| ("rtsp-parse") |                   |  ("webcam-scale")   |
+----------------+                   +--------------------+
        |                                     |
        v                                     v
+----------------+                   +--------------------+
| avdec_h264     |                   |  capsfilter          |
| ("rtsp-convert")|                  |  ("webcam-filter")  |
+----------------+                   |  640x480             |
        |                            +--------------------+
        v                                     |
+----------------+                            |
| videoconvert   |                            |
| ("converter")  |                            |
+----------------+                            |
        |                                     |
        v                                     |
+----------------+                            |
| videoscale     |                            |
| ("video-scale")|                            |
+----------------+                            |
        |                                     |
        v                                     |
+----------------+                            |
| capsfilter     |                            |
| ("video-filter")|                           |
| 640x480        |                            |
+----------------+                            |
        |                                     |
        | (sink_0)                    (sink_1)|
        +------------------+------------------+
                           v
                  +------------------+
                  |   compositor     |
                  | ("compositor")   |
                  +------------------+
                           |
                           v
                  +----------------------+
                  |    videoconvert      |
                  | ("compositor-convert)|
                  +----------------------+
                           |
                           v
                  +------------------+
                  |  autovideosink   |
                  |  ("final-sink")  |
                  +------------------+
```

![Data pipelina image](pipeline_graph.png)

