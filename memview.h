#ifndef MEMVIEW_H
#define MEMVIEW_H

typedef enum memview_result {
    MEMVIEW_OK,
    MEMVIEW_ERR_OPEN,     // the log cannot be opened
    MEMVIEW_ERR_WRITE,    // the output cannot be written
    MEMVIEW_ERR_DAMAGED,  // the log has bad bytes (the output says where)
    MEMVIEW_ERR_IO,       // reading the log failed
} memview_result;

memview_result memview_dump(const char *log_path, const char *out_path);

#endif
