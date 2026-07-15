#include <stdio.h>
#include <gst/gst.h>

typedef struct _StreamData {
    GstElement* source;
    GstElement* depay;
    GstElement* parser;
    GstElement* decoder;
    GstElement* convert;
    GstElement* scale;
    GstElement* filter;
} StreamData;

GstElement* compositor = NULL;

static void pad_added_handler (GstElement* src, GstPad* new_pad, gpointer data) {
    GstElement* next_element = GST_ELEMENT (data);
    GstPad* sink_pad = NULL;
    GstCaps* new_pad_caps = NULL;
    GstStructure* new_pad_struct = NULL;
    const gchar* new_pad_type = NULL;

    sink_pad = gst_element_get_static_pad(next_element, "sink");

    if (gst_pad_is_linked (sink_pad)) {
        gst_object_unref (sink_pad);
        return;
    }

    new_pad_caps = gst_pad_get_current_caps (new_pad);
    new_pad_struct = gst_caps_get_structure (new_pad_caps, 0);
    new_pad_type = gst_structure_get_name (new_pad_struct);

    g_print ("new pad type: %s\n", new_pad_type);

    if (gst_pad_link(new_pad, sink_pad) != GST_PAD_LINK_OK) {
        g_printerr ("Failed to link\n");
    } else {
        g_print("successfully linked\n");
    }

    gst_caps_unref (new_pad_caps);
    gst_object_unref (sink_pad);
};

int main (int argc, char* argv[]) {
    StreamData video_data;
    StreamData web_data;

    GstElement* pipeline;
    GstElement* composition_convert;
    GstElement* final_sink;
    GstBus* bus;
    GstMessage* msg;
    GstStateChangeReturn ret;

    gst_init (&argc, &argv);

    pipeline = gst_pipeline_new ("stream-pipeline");

    /* Common elements */
    compositor = gst_element_factory_make ("compositor", "compositor");
    composition_convert = gst_element_factory_make ("videoconvert", "compositor-convert");
    final_sink = gst_element_factory_make ("autovideosink", "final-sink");

    if (!pipeline) {
        g_printerr ("Failed to create the pipeline!\n");
        return -1;
    }

    
    /* video streaming elements */
    video_data.source = gst_element_factory_make ("rtspsrc", "src");
    video_data.depay = gst_element_factory_make ("rtph264depay", "rtsp-depay");
    video_data.parser = gst_element_factory_make ("h264parse", "rtsp-parse");
    video_data.decoder = gst_element_factory_make ("avdec_h264", "rtsp-convert");
    video_data.convert = gst_element_factory_make ("videoconvert", "converter");
    video_data.scale = gst_element_factory_make ("videoscale", "video-scale");
    video_data.filter = gst_element_factory_make ("capsfilter", "video-filter");

    if (!video_data.source || !video_data.depay || !video_data.parser || 
        !video_data.decoder || !video_data.convert || !video_data.scale || !video_data.filter) {
        g_printerr ("Could not create elements.\n");
        return -1;
    }
    g_object_set (video_data.source, "location", "rtsp://localhost:8554/stream1", NULL);
    g_signal_connect (video_data.source, "pad-added", G_CALLBACK (pad_added_handler), video_data.depay);


    // Web camera streaming
    web_data.source = gst_element_factory_make ("v4l2src", "webcam-source");
    web_data.convert = gst_element_factory_make ("videoconvert", "webcam-convert");
    web_data.scale = gst_element_factory_make ("videoscale", "webcam-scale");
    web_data.filter = gst_element_factory_make ("capsfilter", "webcam-filter");

    if (!web_data.source || !web_data.convert || !web_data.scale || !web_data.filter) {
        g_printerr ("Could not create webcam elements.\n");
        return -1;
    }
    g_object_set (web_data.source, "device", "/dev/video0", NULL);


    /* Adding all elements to the container so we can link them */
    gst_bin_add_many (GST_BIN (pipeline), 
        video_data.source, video_data.depay, video_data.parser, video_data.decoder, video_data.convert, video_data.scale, video_data.filter,
        web_data.source, web_data.convert, web_data.scale, web_data.filter,
        compositor, composition_convert, final_sink, NULL
    );

    /* video branch linking */
    if (!gst_element_link_many (video_data.depay, video_data.parser, video_data.decoder, 
                                video_data.convert, video_data.scale, video_data.filter, NULL)) {
        g_printerr ("Could not link video branch elements.\n");
        return -1;
    }

    /* web camera branch linking */
    if (!gst_element_link_many (web_data.source, web_data.convert, 
            web_data.scale, web_data.filter, NULL)) 
    {
        g_printerr ("Could not linke the web camera elements.\n");
        return -1;
    }

    /* final linking */
    if (!gst_element_link_many (compositor, composition_convert, final_sink, NULL)) {
        g_printerr ("Could not link compositor branch elements");
        return -1;
    }

    /* setting the video resolution to 640x480 */
    GstCaps* video_caps = gst_caps_from_string ("video/x-raw, width=640, height=480");
    g_object_set (video_data.filter, "caps", video_caps, NULL);
    gst_caps_unref (video_caps);

    /* setting the video resolution to 640x480 */
    GstCaps* web_caps = gst_caps_from_string ("video/x-raw, width=640, height=480");
    g_object_set (web_data.filter, "caps", web_caps, NULL);
    gst_caps_unref (web_caps);


    /* Composition configuration */

    GstPadTemplate* comp_pad_temp = gst_element_class_get_pad_template (GST_ELEMENT_GET_CLASS (compositor), "sink_%u");

    /* Input for pad 0 for video */
    GstPad* comp_pad_video = gst_element_request_pad (compositor, comp_pad_temp, NULL, NULL);
    g_object_set (comp_pad_video, "xpos", 0, "ypos", 0, "width", 640, "height", 480, NULL);

    /* Input for pad 1 for web */
    GstPad* comp_pad_web = gst_element_request_pad (compositor, comp_pad_temp, NULL, NULL);
    g_object_set (comp_pad_web, "xpos", 640, "ypos", 0, "width", 640, "height", 480, NULL);

    /* Linking to other branches */
    GstPad* vid_src_pad = gst_element_get_static_pad (video_data.filter, "src");
    GstPad* web_src_pad = gst_element_get_static_pad (web_data.filter, "src");

    if (gst_pad_link (vid_src_pad, comp_pad_video) != GST_PAD_LINK_OK ||
        gst_pad_link (web_src_pad, comp_pad_web) != GST_PAD_LINK_OK        
    ) {
        g_printerr ("Failed to link branches into compositor.\n");
        return -1;
    }

    gst_object_unref (web_src_pad);
    gst_object_unref (vid_src_pad);

    /* Running the pipeline */
    ret = gst_element_set_state (pipeline, GST_STATE_PLAYING);
    g_print("Pipeline started\n");

    g_usleep(500000);
    GST_DEBUG_BIN_TO_DOT_FILE(GST_BIN(pipeline), GST_DEBUG_GRAPH_SHOW_ALL, "my_pipeline");
    g_print ("Generated successfully.\n");

    if (ret == GST_STATE_CHANGE_FAILURE) {
        g_printerr ("Unable to set the pipeline");
        gst_object_unref (pipeline);
        return -1;
    }

    bus = gst_element_get_bus (pipeline);

    msg = gst_bus_timed_pop_filtered (bus, GST_CLOCK_TIME_NONE, GST_MESSAGE_ERROR | GST_MESSAGE_EOS);

    if (msg != NULL) {
        GError* err;
        gchar* debug_info;

        switch (GST_MESSAGE_TYPE (msg)) {
            case GST_MESSAGE_ERROR:
                gst_message_parse_error (msg, &err, &debug_info);
                g_printerr ("Error from element %s: %s\n",
                GST_OBJECT_NAME (msg->src), err->message);
                g_free (debug_info);
                g_clear_error (&err);
            break;

            case GST_MESSAGE_EOS:
                g_print("End of the Stream.\n");
                break;

            default:
                break;
        }
        gst_message_unref(msg);
    }

    gst_element_release_request_pad (compositor, comp_pad_video);
    gst_element_release_request_pad (compositor, comp_pad_web);
    gst_object_unref (comp_pad_video);
    gst_object_unref (comp_pad_web);

    gst_object_unref(bus);
    gst_element_set_state (pipeline, GST_STATE_NULL);
    gst_object_unref (pipeline);

    return 0;
}
