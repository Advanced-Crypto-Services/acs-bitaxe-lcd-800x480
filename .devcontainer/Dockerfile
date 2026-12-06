ARG DOCKER_TAG=v5.1.4
FROM espressif/idf:${DOCKER_TAG}

ENV LC_ALL=C.UTF-8
ENV LANG=C.UTF-8

RUN apt-get update -y && apt-get install udev -y

RUN echo "source /opt/esp/idf/export.sh > /dev/null 2>&1" >> ~/.bashrc
# dependencies.lock is format 2.0.0; the component manager 1.x in this image
# cannot read it. Keep in step with .github/workflows/ci.yml.
RUN bash -c "source /opt/esp/idf/export.sh > /dev/null 2>&1 && pip install -q 'idf-component-manager~=2.0'"

ENTRYPOINT [ "/opt/esp/entrypoint.sh" ]

CMD ["/bin/bash", "-c"]