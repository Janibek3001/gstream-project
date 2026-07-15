#include <stdio.h>
#include <gst/gst.h>

typedef struct _StreamData {
    GstElement* source;
    GstElement* depay;
    GstElement* parser;
    GstElement* decoder;
    GstElement* convert;
    GstElement* sink;
} StreamData;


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
    GstBus* bus;
    GstMessage* msg;
    GstStateChangeReturn ret;

    gst_init (&argc, &argv);

    pipeline = gst_pipeline_new ("stream-pipeline");

    if (!pipeline) {
        g_printerr ("Failed to create the pipeline!\n");
        return -1;
    }

    

    video_data.source = gst_element_factory_make ("rtspsrc", "src");
    video_data.depay = gst_element_factory_make ("rtph264depay", "rtsp-depay");
    video_data.parser = gst_element_factory_make ("h264parse", "rtsp-parse");
    video_data.decoder = gst_element_factory_make ("avdec_h264", "rtsp-convert");
    video_data.convert = gst_element_factory_make ("videoconvert", "converter");
    video_data.sink = gst_element_factory_make ("autovideosink", "sink");

    if (!video_data.source || !video_data.depay || !video_data.parser || 
        !video_data.decoder || !video_data.convert || !video_data.sink) {
        g_printerr ("Could not create elements.\n");
        return -1;
    }

    gst_bin_add_many (GST_BIN (pipeline), video_data.source,
        video_data.depay, video_data.parser, video_data.decoder,
        video_data.convert, video_data.sink, NULL
    );

    if (!gst_element_link_many (video_data.depay, video_data.parser,
        video_data.decoder, video_data.convert, video_data.sink, NULL)) {
            g_printerr ("Could not link the elements. \n");
            return -1;
    }

    g_object_set (video_data.source, "location", "rtsp://localhost:8554/stream1", NULL);

    g_signal_connect (video_data.source, "pad-added", G_CALLBACK (pad_added_handler), video_data.depay);

    // Web camera streaming

    web_data.source = gst_element_factory_make ("v4l2src", "webcam-source");
    web_data.convert = gst_element_factory_make ("videoconvert", "webcam-convert");
    web_data.sink = gst_element_factory_make ("autovideosink", "webcam-sink");


    if (!web_data.source || !web_data.convert || !web_data.sink) {
        g_printerr ("Could not create webcam elements.\n");
        return -1;
    }

    g_object_set (web_data.source, "device", "/dev/video0", NULL);

    gst_bin_add_many (GST_BIN(pipeline), web_data.source, web_data.convert, web_data.sink, NULL);

    if (!gst_element_link_many (web_data.source, web_data.convert, web_data.sink, NULL)) {
        g_printerr ("Could not link the web-cam drivers");
        return -1;
    }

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

    gst_object_unref(bus);
    gst_element_set_state (pipeline, GST_STATE_NULL);
    gst_object_unref (pipeline);

    return 0;
}
