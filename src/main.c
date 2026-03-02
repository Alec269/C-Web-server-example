#ifdef _WIN32

/*
	Simple HTTP Server - Native Win32 Version
	------------------------------------------
	- Uses Winsock2 instead of POSIX sockets
	- Handles basic GET routing
	- Serves static HTML files
*/

#define _WIN32_WINNT 0x0601  // Target Windows 7+
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <winsock2.h>  // make sure to include this before the others
//
#include <windows.h>
#include <ws2tcpip.h>

#pragma comment( lib, "Ws2_32.lib" )  // Link Winsock library

#define PORT 40000  // on windows, certain port ranges are fenced off for wsl/docker/Hyper-v
#define BUFFER_SIZE 1024

//	Windows console control handler
//	Replaces SIGINT/SIGTERM in Linux

BOOL WINAPI ConsoleHandler( DWORD signal )
{
	if ( signal == CTRL_C_EVENT || signal == CTRL_CLOSE_EVENT ) {
		printf( "\nShutting down server...\n" );
		WSACleanup();
		ExitProcess( 0 );
	}
	return TRUE;
}

// To Map URL route to file path.
const char* parseRoute( const char* route )
{
	if ( strcmp( route, "home" ) == 0 )
		return "static/home.html";

	else if ( strcmp( route, "about" ) == 0 )
		return "static/about.html";

	else if ( strcmp( route, "favicon.ico" ) == 0 )
		return "static/favicon.ico";

	// Default fallback
	return "static/notFound.html";
}

// Sends HTTP response + file contents.
void sendHtml( SOCKET sock, const char* file )
{
	FILE* html = fopen( file, "rb" );
	if ( !html ) {
		printf( "Could not open file: %s\n", file );
		return;
	}

	// Determine file size
	fseek( html, 0, SEEK_END );
	long file_size = ftell( html );
	rewind( html );

	// Build HTTP header
	char header[ 256 ];
	snprintf( header, sizeof( header ),
				 "HTTP/1.1 200 OK\r\n"
				 "Content-Type: text/html\r\n"
				 "Content-Length: %ld\r\n"
				 "Connection: close\r\n"
				 "\r\n",
				 file_size );

	// Send header
	send( sock, header, (int)strlen( header ), 0 );

	// Send file in chunks
	char buffer[ BUFFER_SIZE ];
	size_t bytes_read;

	while ( ( bytes_read = fread( buffer, 1, BUFFER_SIZE, html ) ) > 0 ) {
		send( sock, buffer, (int)bytes_read, 0 );
	}

	fclose( html );
}

int main()
{
	// Register console handler (Ctrl+C handling)
	SetConsoleCtrlHandler( ConsoleHandler, TRUE );

	// Initialize Winsock (required on Windows)
	WSADATA wsaData;
	if ( WSAStartup( MAKEWORD( 2, 2 ), &wsaData ) != 0 ) {
		printf( "WSAStartup failed\n" );
		return 1;
	}

	// Create TCP socket (IPv4)
	SOCKET serverSocket = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
	if ( serverSocket == INVALID_SOCKET ) {
		printf( "Socket creation failed\n" );
		WSACleanup();
		return 1;
	}

	// Allow quick restart
	BOOL opt = TRUE;
	setsockopt( serverSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof( opt ) );

	// Configure server address
	struct sockaddr_in serverAddr;
	ZeroMemory( &serverAddr, sizeof( serverAddr ) );

	serverAddr.sin_family = AF_INET;							// IPv4
	serverAddr.sin_addr.s_addr = htonl( INADDR_ANY );	// Listen on all/any interfaces
	serverAddr.sin_port = htons( PORT );					// Port

	// Bind socket
	if ( bind( serverSocket, (struct sockaddr*)&serverAddr, sizeof( serverAddr ) ) ==
		  SOCKET_ERROR ) {

		printf( "Bind failed: %d\n", WSAGetLastError() );
		closesocket( serverSocket );
		WSACleanup();
		return 1;
	}

	// Start listening
	if ( listen( serverSocket, 5 ) == SOCKET_ERROR ) {
		printf( "Listen failed\n" );
		closesocket( serverSocket );
		WSACleanup();
		return 1;
	}

	printf( "Listening on port %d\n", PORT );

	// Main server loop
	while ( 1 ) {
		struct sockaddr_in clientAddr;
		int clientLen = sizeof( clientAddr );

		// Accept client
		SOCKET clientSocket = accept( serverSocket, (struct sockaddr*)&clientAddr, &clientLen );

		if ( clientSocket == INVALID_SOCKET ) {
			printf( "Accepting failed\n" );
			continue;
		}

		printf( "Client connected\n" );

		// Receive HTTP request
		char requestbuf[ BUFFER_SIZE ] = { 0 };
		int bytes = recv( clientSocket, requestbuf, ( BUFFER_SIZE - 1 ), 0 );

		if ( bytes <= 0 ) {
			closesocket( clientSocket );
			continue;
		}

		printf( "%s\n", requestbuf );

		/*
		 * Parse request:
		 * Expected format:
		 *   GET /route HTTP/1.1
		 */
		char* token = requestbuf + 5;			 // Skip "GET /" to get the rout name
		char* route = strtok( token, " " );	 // get route name as token

		if ( route != NULL ) {	// if there is route, then do
			sendHtml( clientSocket, parseRoute( route ) );
		}
		printf( "Client disconnected\n" );
		closesocket( clientSocket );
	}
	// Cleanup (normally unreachable)
	closesocket( serverSocket );
	WSACleanup();

	return 0;
}

#else
#include <arpa/inet.h>	// sockaddr_in, htonl, htons
#include <signal.h>
#include <stdio.h>  // printf, perror
#include <stdlib.h>
#include <string.h>		 // strcmp, strtok
#include <sys/socket.h>	 // socket, bind, listen, accept
#include <unistd.h>		 // close

#define PORT 9090
#define BUFFER_SIZE 1024

/*
 * Maps a URL route to a file path.
 * Example:
 *   GET /home  -> static/home.html
 *   GET /about -> static/about.html
 */
char* parseRoute( const char* route )
{
	if ( strcmp( route, "home" ) == 0 ) {
		return "static/home.html";
	} else if ( strcmp( route, "about" ) == 0 ) {
		return "static/about.html";
	} else if ( strcmp( route, "favicon.ico" ) == 0 ) {
		return "static/favicon.ico";
	}

	// Default fallback (404-style page)
	return "static/notFound.html";
}

/*
 * Sends an HTTP response with file contents.
 * Assumes file exists and is readable.
 */
void sendHtml( int sock, const char* file )
{
	FILE* html = fopen( file, "rb" );
	if ( !html ) {
		perror( "Could not open HTML file" );
		return;
	}

	// Determine file size
	fseek( html, 0, SEEK_END );
	long file_size = ftell( html );
	rewind( html );

	// Build HTTP header
	char header[ 256 ];
	snprintf( header, sizeof( header ),
				 "HTTP/1.1 200 OK\r\n"
				 "Content-Type: text/html\r\n"
				 "Content-Length: %ld\r\n"
				 "Connection: close\r\n"
				 "\r\n",
				 file_size );

	// Send header first
	send( sock, header, strlen( header ), 0 );

	// Send file in chunks
	char buffer[ BUFFER_SIZE ];
	size_t bytes_read;

	while ( ( bytes_read = fread( buffer, 1, BUFFER_SIZE, html ) ) > 0 ) {
		send( sock, buffer, bytes_read, 0 );
	}

	fclose( html );
}

void handle_sigint( int sig )
{
	printf( "\nShutting down server...\n" );
	exit( 0 );
}

int main()
{
	signal( SIGINT, handle_sigint );
	signal( SIGTERM, handle_sigint );
	// Create TCP socket (IPv4)
	int serverSocket = socket( AF_INET, SOCK_STREAM, 0 );
	if ( serverSocket < 0 ) {
		perror( "Socket creation failed" );
		return -1;
	}

	// Allow quick restart of server
	int opt = 1;
	setsockopt( serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof( opt ) );

	// Configure server address
	struct sockaddr_in serverAddr = { 0 };
	serverAddr.sin_family = AF_INET;							// IPv4
	serverAddr.sin_addr.s_addr = htonl( INADDR_ANY );	// Listen on all interfaces
	serverAddr.sin_port = htons( PORT );					// Port 9090

	// Bind socket to address and port
	if ( bind( serverSocket, (struct sockaddr*)&serverAddr, sizeof( serverAddr ) ) < 0 ) {
		perror( "Bind failed" );
		return -1;
	}

	// Begin listening for connections
	if ( listen( serverSocket, 5 ) < 0 ) {
		perror( "Listen failed" );
		return -1;
	}

	printf( "Listening on port %d\n", PORT );

	// Main server loop
	while ( 1 ) {

		struct sockaddr_in clientAddr;
		socklen_t clientLen = sizeof( clientAddr );

		// Accept incoming client
		int clientSocket = accept( serverSocket, (struct sockaddr*)&clientAddr, &clientLen );

		if ( clientSocket < 0 ) {
			perror( "Accept failed" );
			continue;
		}

		printf( "Client connected\n" );

		// Read HTTP request
		char requestbuf[ BUFFER_SIZE ] = { 0 };
		recv( clientSocket, requestbuf, BUFFER_SIZE - 1, 0 );

		// Print raw request (for debugging)
		printf( "%s\n", requestbuf );

		/*
		 * Basic parsing:
		 * Request format:
		 *   GET /route HTTP/1.1
		 *
		 * Skip "GET /" (5 chars) and extract route
		 */
		char* token = requestbuf + 5;
		char* route = strtok( token, " " );

		// Send matching file
		sendHtml( clientSocket, parseRoute( route ) );

		printf( "Client disconnected\n" );

		close( clientSocket );
	}

	close( serverSocket );
	return 0;
}
#endif
