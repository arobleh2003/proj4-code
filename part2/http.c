#include "http.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define BUFSIZE 512

const char *get_mime_type(const char *file_extension) {
    if (strcmp(".txt", file_extension) == 0) {
        return "text/plain";
    } else if (strcmp(".html", file_extension) == 0) {
        return "text/html";
    } else if (strcmp(".jpg", file_extension) == 0) {
        return "image/jpeg";
    } else if (strcmp(".png", file_extension) == 0) {
        return "image/png";
    } else if (strcmp(".pdf", file_extension) == 0) {
        return "application/pdf";
    } else if (strcmp(".mp3", file_extension) == 0) {
        return "audio/mpeg";
    }

    return NULL;
}

int read_http_request(int fd, char *resource_name) {
    // TODO Not yet implemented
    int fd_copy = dup(fd);
    if (fd_copy == -1) {
        perror("dup");
        return -1;
    }
    FILE *socket_stream = fdopen(fd_copy, "r");
    if (socket_stream == NULL) {
        perror("fdopen");
        close(fd_copy);
        return -1;
    }
    // Disable the usual stdio buffering
    if (setvbuf(socket_stream, NULL, _IONBF, 0) != 0) {
        perror("setvbuf");
        fclose(socket_stream);
        return -1;
    }

    char buf[BUFSIZE];
    char request_line[BUFSIZE] = {0};
    int got_request_line = 0;


    // Read line-by-line
    while (fgets(buf, BUFSIZE, socket_stream) != NULL) {
        if (!got_request_line && strlen(buf) > 2) {  // Ignore lines like "\r\n"
            strncpy(request_line, buf, BUFSIZE - 1);
            got_request_line = 1;
        }

        // Look for end of headers (empty line)
        if (strcmp(buf, "\r\n") == 0) {
            break;
        }
    }

    if (ferror(socket_stream)) {
        perror("fgets");
        fclose(socket_stream);
        return -1;
    }

    if (fclose(socket_stream) != 0) {
        perror("fclose");
        return -1;
    }


    // Now we parse the saved request line

    // Example request_line: "GET /quote.txt HTTP/1.0\r\n"

    char *method = strtok(request_line, " "); // point to GET
    char *resource = strtok(NULL, " "); // points to /quote.txt"
    // We can ignore the HTTP version (third token)

    if (method == NULL || resource == NULL) {
        fprintf(stderr, "Invalid HTTP request line\n");
        return -1;
    }

    if (strcmp(method, "GET") != 0) { //Only GET method is supported
        fprintf(stderr, "Unsupported HTTP method: %s\n", method);
        return -1;
    }

    if (resource == NULL || resource[0] != '/') { //Resource must start with "/"
        fprintf(stderr, "Malformed resource path\n");
        return -1;
}
    // Copy the resource path to resource_name
    strncpy(resource_name, resource, BUFSIZE - 1); //Copies /quote.txt into the resource_name buffer
    resource_name[BUFSIZE - 1] = '\0'; // Ensure null-termination

    return 0;
}



int write_http_response(int fd, const char *resource_path) {
    // TODO Not yet implemented
    //checking if file exist
    struct stat file_info;
    if (stat(resource_path, &file_info) == -1) {
        const char *not_found_response =
            "HTTP/1.0 404 Not Found\r\n"
            "Content-Length: 0\r\n"
            "\r\n";
        write(fd, not_found_response, strlen(not_found_response));
        return 0;
    }

    const char *final_mime_type = get_mime_type(strrchr(resource_path, '.'));
    // const char *final_mime_type = mime_type;

    // Build the header
    char header[BUFSIZE];
    snprintf(header, BUFSIZE,
        "HTTP/1.0 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %ld\r\n"
        "\r\n",
        final_mime_type, file_info.st_size);


    //write header, writing to the TCP socket in chunks
    int header_len = strlen(header);
    int total_written = 0;
    while (total_written < header_len) {
        int bytes_written = write(fd, header + total_written, header_len - total_written);
        if (bytes_written <= 0) {
            perror("write failed");
            return -1;
        }
        total_written += bytes_written;
    }

    //open file for reading only
    int fd_file = open(resource_path, O_RDONLY);
    if (fd_file == -1) {
        perror("Failed to open resource file");
        return -1;
    }

    char file_buffer[BUFSIZE];

 //read file bufsized blocks
    int bytes_read;
    while ((bytes_read = read(fd_file, file_buffer, BUFSIZE)) > 0) {
        int written = 0;

        while (written < bytes_read) { //write each chunk
            int bytes_written = write(fd, file_buffer + written, bytes_read - written);
            if (bytes_written <= 0) {
                perror("write failed");
                close(fd_file);
                return -1;
            }
            written += bytes_written;
        }
    }

    if (close(fd_file)!= 0){
        perror("close fd_file");
        return-1;
    }
    return 0;
}
