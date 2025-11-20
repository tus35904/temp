#include <furi.h>
#include <furi_hal.h>
#include <flipper_format.h>

#include <gui/gui.h>
#include <input/input.h>

#include "helpers/subghz_txrx.h"

#include "helloflipper_icons.h"

#define TAG "SubGhz"

int chargePercent = 0;

FuriString* EncodeBits(uint64_t payload)
{
    FuriString* out = furi_string_alloc();
    furi_string_cat_str(out, "1400 ");
    for (unsigned int i = 0; i < sizeof(payload); i++) {
        if ((payload >> i) & 1) {
            furi_string_cat_str(out, "750 ");
        } else { 
            furi_string_cat_str(out, "250 ");
        }
    } 

    return out;
}

uint8_t Sum8(uint32_t data, size_t size)
{
    uint8_t checksum = 0;
    for (size_t i = 0; i < size; ++i) {
        checksum += (uint8_t)((data >> i*8) & 0xFF);
    }
    return checksum;
}

uint64_t generatePayload(int mode, uint8_t intensity, uint16_t ID, uint8_t Channel)
{

    /*
    [PREFIX        ] = SYNC
    [TRANSMITTER ID] =     XXXXXXXXXXXXXXXX
    [CHANNEL       ] =                     XXXX
    [MODE          ] =                         XXXX
    [STRENGTH      ] =                             XXXXXXXX
    [CHECKSUM      ] =                                     XXXXXXXX
    [END           ] =                                             00
    */

    //Made by refrencing CaiXianlinEncoder

    // 0 = shock
    // 1 = vibrate
    // 2 = sound

    uint8_t typeVal = 0;
    
    switch (mode) {
        case 0:
            typeVal = 0x01;
            break;
        case 1:
            typeVal = 0x02;
            break;
        case 2:
            typeVal = 0x03;
            intensity = 0;  // Sound intensity must be 0 for some shockers, otherwise it wont work, or they soft lock until restarted
            break;
        default:
            return 0; //error
    }

    typeVal = 0x02; //ensure nothing bad happens during testing

    if (intensity > 99) intensity = 99;

    uint32_t payload = ((uint32_t) ID << 16) | ((uint32_t) (Channel & 0xF) << 12) | ((uint32_t)(typeVal & 0xF) << 8) | (uint32_t) intensity;

    uint8_t checksum = Sum8(payload, 4);

    uint64_t data = ((uint64_t)(payload) << 8) | ((uint64_t)(checksum));

    data <<= 3; // Shift the data left by 3 bits to add the postamble (3 bits of 0)
    
    return data;
}


FlipperFormat* generateSubGHZ(uint64_t payload)
{
    FlipperFormat* sub = flipper_format_string_alloc();
    flipper_format_write_header_cstr(sub, "Flipper SubGhz Key File", 1);
    flipper_format_write_string_cstr(sub, "Frequency", "433950000");
    flipper_format_write_string_cstr(sub, "Preset", "FuriHalSubGhzPresetOok270Async");
    flipper_format_write_string_cstr(sub, "Protocol", "RAW");

    flipper_format_write_string(sub, "RAW_Data", EncodeBits(payload));

    return sub;
}


int radioTest(){

    //FlipperFormat* signal = generateSubGHZ(generatePayload(1, 50, 10, 0));
    generateSubGHZ(generatePayload(1, 50, 10, 0));
    //ubGhzTxRx* txrx = subghz_txrx_alloc();
    
    

    return 0;
    //subghz_txrx_tx_start(txrx, signal);
}


int drawProgBar(Canvas* canvas) {
    int w = 128;
    int h = 64;

    int margin = 5;
    int barH = 10;

    //draw frame
    canvas_draw_frame(canvas, margin, ((h/4)*3) - barH/2, w - margin, barH);
    canvas_draw_box(canvas, margin, ((h/4)*3) - barH/2, (w - margin) * (chargePercent/100.0), barH);

    char str[3];
    snprintf(str, 3, "%d", chargePercent);
    const char* percentStr = str;

    canvas_draw_str(canvas, (w/2) - canvas_string_width(canvas, percentStr)/2, ((h/4)*3) - margin - 2, percentStr);
    return 0;
}

int changeCharge(int delta) {
    chargePercent += delta;

    if (chargePercent >= 100) chargePercent = 100;
    else if(chargePercent <= 0) chargePercent = 0;

    return 0;
}

// Screen is 128x64 px
static void app_draw_callback(Canvas* canvas, void* ctx) {
    UNUSED(ctx);

    canvas_clear(canvas);

    drawProgBar(canvas);
    // canvas_draw_icon(canvas, image_position.x % 128, image_position.y % 64, &I_airplane);
    // if (pixel_visible) {
    //     canvas_draw_line(canvas, pixel_position.x % 128, pixel_position.y % 64, pixel_position.x % 128, pixel_position.y % 64);
    // }
}

static void app_input_callback(InputEvent* input_event, void* ctx) {
    furi_assert(ctx);

    FuriMessageQueue* event_queue = ctx;
    furi_message_queue_put(event_queue, input_event, FuriWaitForever);
}

int32_t helloflipper_main(void* p) {
    UNUSED(p);

    FuriMessageQueue* event_queue = furi_message_queue_alloc(8, sizeof(InputEvent));

    ViewPort* view_port = view_port_alloc();
    view_port_draw_callback_set(view_port, app_draw_callback, view_port);
    view_port_input_callback_set(view_port, app_input_callback, event_queue);

    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, view_port, GuiLayerFullscreen);

    InputEvent event;

    bool running = true;
    while(running) {
        if(furi_message_queue_get(event_queue, &event, 100) == FuriStatusOk) {
            if((event.type == InputTypePress) || (event.type == InputTypeRepeat)) {
                switch(event.key) {
                case InputKeyLeft:
                    changeCharge(-1);
                    break;
                case InputKeyRight:
                    changeCharge(1);
                    break;
                case InputKeyUp:
                    changeCharge(10);
                    break;
                case InputKeyDown:
                    changeCharge(-10);
                    break;
                case InputKeyOk:
                    radioTest();
                    break;
                default:
                    running = false;
                    break;
                }
            }
        }

        view_port_update(view_port);
    }

    view_port_enabled_set(view_port, false);
    gui_remove_view_port(gui, view_port);
    view_port_free(view_port);
    furi_message_queue_free(event_queue);

    furi_record_close(RECORD_GUI);


    return 0;
}


