FROM ubuntu:22.04

VOLUME /data

RUN apt update && \
      apt install -y sudo \
            lsb-release \
            pip \
            python3 \
            openssh-server \
            git

ARG DEBIAN_FRONTEND="noninteractive"
ARG tz="Etc/UTC"
ENV TZ=${tz}

RUN git clone https://github.com/facebookincubator/velox.git
WORKDIR /velox
RUN /bin/bash -o pipefail ./scripts/setup-ubuntu.sh

RUN make TREAT_WARNINGS_AS_ERRORS=0

# Configure ssh server
RUN mkdir -p /var/run/sshd
RUN sed -i 's/#PermitRootLogin prohibit-password/PermitRootLogin yes/' /etc/ssh/sshd_config
RUN echo 'root:root' | chpasswd
EXPOSE 22

# Start ssh server
CMD ["/usr/sbin/sshd", "-D"]